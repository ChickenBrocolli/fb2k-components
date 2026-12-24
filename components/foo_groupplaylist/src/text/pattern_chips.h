#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// One line of a title formatting pattern as chips, for the chip mode of the preset editor, and back.
// Standard library only, so the unit tests build without the foobar2000 SDK.
//
// A chip is one of three kinds:
// - a field: %album%, or [Disc %discnumber%] with text before or after it that shows only with the field's value;
// - text: plain characters, quoted parts included, such as " - " or '(';
// - code: anything else, kept as it was written: a function, a [ ] around more than one field, colour marks < >,
//   a comment line, or the rest of a line with a syntax error.
// A chip parsed from a pattern keeps the characters it was parsed from (source), so a line turned into chips and
// back is the same line. A chip made or changed in the editor has no source and is written in one plain form.

struct PatternChip {
	enum class Kind { Field, Text, Code };
	Kind kind = Kind::Text;
	// Field: the name between the % signs. Text: the characters it shows. Code: what was written.
	std::string text;
	// Field only: the characters shown before and after its value, and whether it hides when the field is empty
	// (written in [ ]). A field with characters before or after it always hides.
	std::string before;
	std::string after;
	bool hidesWhenEmpty = false;
	std::string source;
};

inline PatternChip FieldChip(std::string name, std::string before = "", std::string after = "", bool hidesWhenEmpty = true) {
	PatternChip chip;
	chip.kind = PatternChip::Kind::Field;
	chip.text = std::move(name);
	chip.before = std::move(before);
	chip.after = std::move(after);
	chip.hidesWhenEmpty = hidesWhenEmpty || !chip.before.empty() || !chip.after.empty();
	return chip;
}

inline PatternChip TextChip(std::string text) {
	PatternChip chip;
	chip.text = std::move(text);
	return chip;
}

inline PatternChip CodeChip(std::string code) {
	PatternChip chip;
	chip.kind = PatternChip::Kind::Code;
	chip.text = std::move(code);
	return chip;
}

namespace pattern_chips_detail {

// Characters with a meaning in a pattern: fields, functions, [ ] sections, quotes, and the Default UI's colour marks.
inline bool IsSpecial(char c) {
	return c == '%' || c == '$' || c == '[' || c == ']' || c == '\'' || c == '<' || c == '>';
}

// Characters written in quotes: the special ones, and ( ), which foobar2000 leaves out of the result when they stand
// bare in text (checked in 2.26: "[%album% (y)]" gives the album alone, "[%album% '(y)']" the album and "(y)").
inline bool NeedsQuotes(char c) {
	return IsSpecial(c) || c == '(' || c == ')';
}

// A line whose first characters after spaces and tabs are //.
inline bool IsComment(std::string_view line) {
	const size_t first = line.find_first_not_of(" \t");
	return first != std::string_view::npos && line.compare(first, 2, "//") == 0;
}

// The text as a pattern writes it: special characters and ( ) in quotes, a quote itself as ''.
inline std::string Quoted(std::string_view text) {
	std::string out;
	for (size_t at = 0; at < text.size();) {
		if (text[at] == '\'') {
			out += "''";
			++at;
		} else if (NeedsQuotes(text[at])) {
			out += '\'';
			for (; at < text.size() && NeedsQuotes(text[at]) && text[at] != '\''; ++at) out += text[at];
			out += '\'';
		} else {
			out += text[at++];
		}
	}
	return out;
}

// Plain text from at: ordinary characters and quoted parts, up to a special character outside quotes. '' is a quote,
// and a quote that is never closed runs to the end, as foobar2000 reads it: openQuote says so. Returns the characters the
// text shows.
inline std::string ReadText(std::string_view line, size_t& at, bool* openQuote = nullptr) {
	std::string shown;
	while (at < line.size()) {
		const char c = line[at];
		if (c == '\'') {
			const size_t close = line.find('\'', at + 1);
			if (close == at + 1) {
				shown += '\'';
				at += 2;
				continue;
			}
			const size_t end = close == std::string_view::npos ? line.size() : close;
			shown.append(line.substr(at + 1, end - at - 1));
			at = close == std::string_view::npos ? line.size() : close + 1;
			if (openQuote && close == std::string_view::npos) *openQuote = true;
		} else if (IsSpecial(c)) {
			break;
		} else {
			shown += c;
			++at;
		}
	}
	return shown;
}

// The end of a $function(...) or [ ... ] that starts at at: just past its closing character, or npos when it is never
// closed. Quotes, %fields%, ( ) and [ ] inside it are skipped as a whole.
inline size_t EndOfGroup(std::string_view line, size_t at, char open, char close) {
	int depth = 0;
	for (size_t walk = at; walk < line.size(); ++walk) {
		const char c = line[walk];
		if (c == '\'') {
			walk = line.find('\'', walk + 1);
			if (walk == std::string_view::npos) return std::string_view::npos;
		} else if (c == '%') {
			walk = line.find('%', walk + 1);
			if (walk == std::string_view::npos) return std::string_view::npos;
		} else if (c == open) {
			++depth;
		} else if (c == close && --depth == 0) {
			return walk + 1;
		}
	}
	return std::string_view::npos;
}

inline bool IsFunctionNameChar(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

inline bool StartsFieldOrGroup(char c) {
	return c == '%' || c == '$' || c == '[';
}

// The end of the %field%, $function(...) or [ ... ] that starts at at: just past its last character, or npos when it is
// never closed. foobar2000 then reads the rest of the line as part of it.
inline size_t EndOfFieldOrGroup(std::string_view line, size_t at) {
	if (line[at] == '%') {
		const size_t close = line.find('%', at + 1);
		return close == std::string_view::npos || close == at + 1 ? std::string_view::npos : close + 1;
	}
	if (line[at] == '[') return EndOfGroup(line, at, '[', ']');
	size_t open = at + 1;
	while (open < line.size() && IsFunctionNameChar(line[open])) ++open;
	return open < line.size() && line[open] == '(' ? EndOfGroup(line, open, '(', ')') : std::string_view::npos;
}

// [ text %field% text ] with plain text around one field, or nothing.
inline bool ReadBracketedField(std::string_view inside, PatternChip& chip) {
	size_t at = 0;
	std::string before = ReadText(inside, at);
	if (at >= inside.size() || inside[at] != '%') return false;
	const size_t close = inside.find('%', at + 1);
	if (close == std::string_view::npos || close == at + 1) return false;
	std::string name(inside.substr(at + 1, close - at - 1));
	at = close + 1;
	std::string after = ReadText(inside, at);
	if (at != inside.size()) return false;
	chip = FieldChip(std::move(name), std::move(before), std::move(after), true);
	return true;
}

} // namespace pattern_chips_detail

// The pattern for one chip: its source when it has one, otherwise the plain form.
inline std::string PatternOfChip(const PatternChip& chip) {
	using namespace pattern_chips_detail;
	if (!chip.source.empty()) return chip.source;
	switch (chip.kind) {
	case PatternChip::Kind::Field: {
		const std::string field = "%" + chip.text + "%";
		if (!chip.hidesWhenEmpty && chip.before.empty() && chip.after.empty()) return field;
		return "[" + Quoted(chip.before) + field + Quoted(chip.after) + "]";
	}
	case PatternChip::Kind::Text: return Quoted(chip.text);
	default: return chip.text;
	}
}

namespace pattern_chips_detail {

// Text with a quote never closed, or code never closed.
inline bool TakesInWhatFollows(const PatternChip& chip) {
	if (chip.kind == PatternChip::Kind::Text) {
		size_t at = 0;
		bool openQuote = false;
		ReadText(chip.source, at, &openQuote);
		return openQuote;
	}
	return chip.kind == PatternChip::Kind::Code && !chip.text.empty() && StartsFieldOrGroup(chip.text[0])
		&& EndOfFieldOrGroup(chip.text, 0) == std::string_view::npos;
}

// Before another chip, a chip that would take it in is written as the text it shows, in the plain form. At the end of the
// line it stays as written.
inline std::vector<PatternChip> WithOpenChipsAsText(std::vector<PatternChip> chips) {
	for (size_t index = 0; index + 1 < chips.size(); ++index) {
		if (TakesInWhatFollows(chips[index])) chips[index] = TextChip(chips[index].text);
	}
	return chips;
}

} // namespace pattern_chips_detail

// A line that starts with // is a comment, which shows nothing: text that starts so has its first / in quotes.
inline std::string PatternOfChips(const std::vector<PatternChip>& chips) {
	std::string pattern;
	for (const PatternChip& chip : pattern_chips_detail::WithOpenChipsAsText(chips)) pattern += PatternOfChip(chip);
	if (!chips.empty() && chips[0].kind == PatternChip::Kind::Text) {
		const size_t first = pattern.find_first_not_of(" 	");
		if (first != std::string::npos && pattern.compare(first, 2, "//") == 0) pattern.replace(first, 1, "'/'");
	}
	return pattern;
}

// The chips of one line of a pattern. Every chip keeps its source, so PatternOfChips gives the line back.
inline std::vector<PatternChip> ChipsOfPattern(std::string_view line) {
	using namespace pattern_chips_detail;
	std::vector<PatternChip> chips;
	const auto add = [&](PatternChip chip, size_t from, size_t to) {
		chip.source = std::string(line.substr(from, to - from));
		chips.push_back(std::move(chip));
	};
	const auto addRest = [&](size_t from) { add(CodeChip(std::string(line.substr(from))), from, line.size()); };

	// The compiler skips a comment, so it is one piece of code.
	if (IsComment(line)) {
		addRest(0);
		return chips;
	}

	for (size_t at = 0; at < line.size();) {
		const size_t start = at;
		const char c = line[at];
		if (StartsFieldOrGroup(c)) {
			const size_t end = EndOfFieldOrGroup(line, at);
			if (end == std::string_view::npos) {
				addRest(start);
				break;
			}
			at = end;
			// Without its first and last characters.
			const std::string_view inside = line.substr(start + 1, end - start - 2);
			PatternChip field;
			if (c == '%') add(FieldChip(std::string(inside), "", "", false), start, at);
			else if (c == '[' && ReadBracketedField(inside, field)) add(std::move(field), start, at);
			else add(CodeChip(std::string(line.substr(start, at - start))), start, at);
		} else if (c == '<' || c == '>' || c == ']') {
			while (at < line.size() && line[at] == c) ++at;
			add(CodeChip(std::string(line.substr(start, at - start))), start, at);
		} else {
			std::string shown = ReadText(line, at);
			add(TextChip(std::move(shown)), start, at);
		}
	}
	return chips;
}

// Where the chip at selected is once the chips are written as a pattern and read back. Two text chips side by side read
// back as one, so the chips after them move up; the text chips themselves become the one they joined. Nothing when no
// chip is left.
inline std::optional<size_t> ChipAfterReading(const std::vector<PatternChip>& chips, size_t selected) {
	// The chips before the selected one are written as they are in the whole line, where another chip follows them.
	const std::vector<PatternChip> closed = pattern_chips_detail::WithOpenChipsAsText(chips);
	const size_t start = PatternOfChips(std::vector<PatternChip>(closed.begin(), closed.begin() + static_cast<std::ptrdiff_t>((std::min)(selected, closed.size())))).size();
	const std::vector<PatternChip> read = ChipsOfPattern(PatternOfChips(closed));
	if (read.empty()) return std::nullopt;
	size_t end = 0;
	for (size_t index = 0; index < read.size(); ++index) {
		end += read[index].source.size();
		if (end > start) return index;
	}
	return read.size() - 1;
}

// The text as an edit box of one line gives it back: without line breaks.
inline std::string OneLine(std::string text) {
	std::erase_if(text, [](char c) { return c == '\r' || c == '\n'; });
	return text;
}

// A whole pattern of one or more lines as the one line it is kept as. Joined to the next line, a comment would hide it or
// show as text, so comment lines are left out. A // inside a quote open from the line before is text, as in WithColorMarks
// (text_parts.h). One line alone stays as it is.
inline std::string OneLinePattern(std::string_view text) {
	if (text.find('\n') == std::string_view::npos) return OneLine(std::string(text));
	std::string pattern;
	bool quoted = false;
	for (size_t at = 0; at < text.size();) {
		const size_t end = (std::min)(text.find('\n', at), text.size());
		const std::string_view line = text.substr(at, end - at);
		at = end + 1;
		if (!quoted && pattern_chips_detail::IsComment(line)) continue;
		if (std::count(line.begin(), line.end(), '\'') % 2 != 0) quoted = !quoted;
		pattern += line;
	}
	return OneLine(std::move(pattern));
}

// The chip changed in the editor: it is written in the plain form from now on.
inline void ForgetSource(PatternChip& chip) {
	chip.source.clear();
}
