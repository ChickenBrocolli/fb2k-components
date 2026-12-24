#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "groups/group_preset.h"
#include "groups/info_lines.h"
#include "text/pattern_check.h"
#include "text/pattern_chips.h"

// The text lines beside a cover, read from a preset: what each line is and where its value comes from. The panel and
// the preset editor both use this one reading.
// Standard library only, so the unit tests build without the foobar2000 SDK.

// How the lines of a cover text are joined: with a plain | , or with each line's | inside its own [ ], so the line break
// shows only after a line with a value, as in "[%album%|][%date%|][%genre%]".
enum class CoverBreaks { Plain, AfterAValue };

struct CoverText {
	std::vector<std::string> lines;
	CoverBreaks breaks = CoverBreaks::Plain;
};

// Whether the line is one [ ] section from its first character to its last, quotes counted as text.
inline bool IsOneSection(const std::string& line) {
	if (line.size() < 2 || line.front() != '[' || line.back() != ']') return false;
	int depth = 0;
	bool quoted = false;
	for (size_t index = 0; index < line.size(); ++index) {
		const char c = line[index];
		if (c == '\'') quoted = !quoted;
		else if (!quoted && c == '[') ++depth;
		else if (!quoted && c == ']' && --depth == 0) return index + 1 == line.size();
	}
	return false;
}

// Whether the line breaks only after a value when the cover text joins its breaks so (CoverBreaks::AfterAValue): a line
// that is one [ ] section, whose break goes inside it, or an empty line, which takes no row. Any other line shows what
// it shows, as on its own, and keeps a plain break: wrapping it in [ ] would hide its text along with an empty field.
inline bool BreaksAfterAValue(const std::string& line) {
	return line.empty() || IsOneSection(line);
}

inline std::string JoinCoverText(const std::vector<std::string>& lines, CoverBreaks breaks) {
	std::string pattern;
	for (size_t index = 0; index < lines.size(); ++index) {
		const bool last = index + 1 == lines.size();
		if (breaks == CoverBreaks::Plain || last || !BreaksAfterAValue(lines[index])) {
			pattern += lines[index];
			if (!last) pattern += '|';
		} else if (lines[index].empty()) {
			pattern += "[|]";
		} else {
			pattern += lines[index].substr(0, lines[index].size() - 1) + "|]";
		}
	}
	return pattern;
}

// The cover text as lines that each stand alone as a pattern. A text whose | cut its [ ] sections, such as
// "[%album%|][%date%|][%genre%]", reads as the lines "[%album%]", "[%date%]" and "[%genre%]" when they join back to
// the same text. Any other text that cannot be cut so is one line, as it is written.
inline CoverText SplitCoverText(const std::string& pattern) {
	CoverText text;
	if (pattern.empty()) return text;
	const std::vector<std::string> pieces = PatternLines(pattern);
	bool whole = true;
	for (const std::string& piece : pieces) whole = whole && WholePatternOf(piece) == piece;
	if (whole) {
		text.lines = pieces;
		return text;
	}
	std::vector<std::string> lines;
	for (const std::string& piece : pieces) {
		const std::optional<std::string> line = WholePatternOf(piece);
		if (!line) break;
		// "[|]" is an empty line's break.
		lines.push_back(*line == "[]" ? std::string() : *line);
	}
	if (lines.size() == pieces.size() && JoinCoverText(lines, CoverBreaks::AfterAValue) == pattern) {
		text.lines = std::move(lines);
		text.breaks = CoverBreaks::AfterAValue;
		return text;
	}
	text.lines = { pattern };
	return text;
}

struct PresetCoverText {
	std::vector<std::string> lines;
	// Per line, its first piece between the | of the cover text: the place of its name and tick (GroupPreset::coverLines).
	std::vector<size_t> firstPieces;
	CoverBreaks breaks = CoverBreaks::Plain;
	// Off for a text without marks that cannot be cut into lines that stand alone: its lines are its pieces as written,
	// and only the whole text can be formatted.
	bool cut = true;
};

// The lines the preset marks (GroupPreset::coverLinesMarked), or those the text alone reads as (SplitCoverText).
inline PresetCoverText ReadCoverText(const GroupPreset& preset) {
	PresetCoverText read;
	if (preset.coverPattern.empty()) return read;
	std::vector<std::string> pieces = PatternLines(preset.coverPattern);
	if (preset.coverLinesMarked) {
		for (size_t piece = 0; piece < pieces.size(); ++piece) {
			if (piece > 0 && CoverLineAt(preset, piece).joined) {
				read.lines.back() += '|' + pieces[piece];
			} else {
				read.lines.push_back(std::move(pieces[piece]));
				read.firstPieces.push_back(piece);
			}
		}
		return read;
	}
	CoverText text = SplitCoverText(preset.coverPattern);
	read.breaks = text.breaks;
	read.cut = text.lines.size() == pieces.size();
	read.lines = read.cut ? std::move(text.lines) : std::move(pieces);
	for (size_t piece = 0; piece < read.lines.size(); ++piece) read.firstPieces.push_back(piece);
	return read;
}

// The name kept for a line named after its first field: a line the user adds in the preset editor, until the user
// changes its name. It follows the line's first field as that changes, and is empty while the line has none.
constexpr char kFirstFieldName[] = "@";

// The first field of a line of a pattern, such as "date" in "[Year %date%]|[%genre%]": the first field the preset
// editor shows as a chip (ChipsOfPattern). A field inside a function is not one. Empty for none.
inline std::string FirstFieldOf(std::string_view line) {
	for (const PatternChip& chip : ChipsOfPattern(line)) {
		if (chip.kind == PatternChip::Kind::Field) return chip.text;
	}
	return {};
}

// The name a cover text line shows before its value (CoverLineInfo::name), as kept:
// - kFirstFieldName names the line after its first field (FirstFieldOf), with the field's name where it shows;
// - "@" and the key of an item (info_lines.h) is that item's name, in English, translated where it shows, so it follows
//   the UI language;
// - any other name is shown as written, a written name that starts with "@" kept with one more "@". Empty for no name.
struct CoverLineName {
	enum class Kind { Written, Item, Field };
	Kind kind = Kind::Written;
	// Written: the name as shown. Item: the item's English name. Field: the field, empty while the line has none.
	std::string text;
	bool operator==(const CoverLineName&) const = default;
};

// line: the line as the preset editor shows it, whose first field names it when it is so named.
inline CoverLineName ReadCoverLineName(const std::string& kept, std::string_view line) {
	using Kind = CoverLineName::Kind;
	if (kept == kFirstFieldName) return { Kind::Field, FirstFieldOf(line) };
	if (kept.empty() || kept[0] != '@') return { Kind::Written, kept };
	if (const InfoItem* item = InfoItemOfEntry(kept)) return { Kind::Item, item->name };
	return { Kind::Written, kept.substr(kept.compare(0, 2, "@@") == 0 ? 1 : 0) };
}

// The name as kept for a name written by the user.
inline std::string KeptCoverLineName(const std::string& written) {
	return !written.empty() && written[0] == '@' ? "@" + written : written;
}

// The name as kept for an item's line: the item's key while the item names itself (InfoItem::labelled), else none.
inline std::string ItemCoverLineName(const InfoItem& item) {
	return item.labelled ? InfoItemEntry(item) : std::string();
}

// What stands between two values made in one go. foobar2000 passes it through from a pattern as it is. A tag hardly ever
// holds this control character, but nothing here keeps it out: a value with one is cut there, so the lines after it show
// one place too low for that track.
constexpr char kValueSeparator = '\x1f';

// One line beside a cover, as it shows.
struct CoverLine {
	// What gives the value: the pattern, formatted on its own, or, when piece is set, that piece of the formatted
	// CoverLines::text (formatting it once gives every such line). The pattern of a piece that cannot stand alone is empty.
	std::string pattern;
	std::optional<size_t> piece;
	// Its first piece between the | of the cover text (PresetCoverText::firstPieces).
	size_t source = 0;
	// The name shown before the value (ReadCoverLineName).
	CoverLineName name;
	// Whether a change of its value starts a new cover. A line that does not lists the values of its cover's tracks
	// (GroupPreset::listedLines, group_values.h).
	bool splits = true;
	// Whether it keeps its row when its value is empty: only a line written empty, a gap the user left. The row of any
	// other line that gives nothing goes to the lines below, whichever lines are hidden.
	bool takesRow = false;
};

struct CoverLines {
	std::vector<CoverLine> lines;
	// The cover text as one pattern, and what cuts its formatted text into the pieces of the lines. Between lines that
	// each stand alone it is kValueSeparator, so a | in a tag or in a line moves no line.
	std::string text;
	char lineBreak = '|';
	// Every line of the cover text, none hidden: then text formatted as a whole changes where any of its lines does.
	bool wholeText = false;
};

// The lines a preset shows beside its covers: the lines of its cover text (ReadCoverText) in their order, but those
// hidden (GroupPreset::coverLines). They are pieces of the cover text formatted once, except where that would make a
// line depend on another: when the text breaks only after a value, or when a line, such as one with an open quote or a %
// without its partner, would run into the next. Then each line is formatted on its own.
inline CoverLines ResolveCoverLines(const GroupPreset& preset) {
	CoverLines cover;
	if (!ShowsCoverText(preset.coverDisplay) || preset.coverPattern.empty()) return cover;
	const PresetCoverText read = ReadCoverText(preset);
	const std::vector<std::string>& written = read.lines;
	const bool closed = std::all_of(written.begin(), written.end(), [](const std::string& line) {
		return WholePatternOf(line) == line && ProblemOfPattern(line) == PatternProblem::None;
	});
	const bool pieces = !read.cut || (closed && read.breaks == CoverBreaks::Plain);
	cover.text = preset.coverPattern;
	if (read.cut && pieces) {
		cover.lineBreak = kValueSeparator;
		cover.text.clear();
		for (size_t index = 0; index < written.size(); ++index) {
			if (index > 0) cover.text += kValueSeparator;
			cover.text += written[index];
		}
	}
	cover.wholeText = closed || !read.cut;
	for (size_t index = 0; index < written.size(); ++index) {
		const CoverLineInfo info = CoverLineAt(preset, read.firstPieces[index]);
		if (!info.shown) {
			cover.wholeText = false;
			continue;
		}
		CoverLine line;
		line.source = read.firstPieces[index];
		line.pattern = read.cut ? written[index] : WholePatternOf(written[index]).value_or(std::string());
		if (pieces) line.piece = index;
		// The first piece of a text that cannot be cut has the name of the one line the editor shows (InfoLinesOfPreset).
		line.name = ReadCoverLineName(info.name, read.cut || index > 0 ? written[index] : preset.coverPattern);
		line.splits = std::find(preset.listedLines.begin(), preset.listedLines.end(), written[index]) == preset.listedLines.end();
		line.takesRow = written[index].empty();
		cover.lines.push_back(std::move(line));
	}
	return cover;
}

// The value of a line for one track. formatLine() formats the line's pattern; coverPieces() gives CoverLines::text
// formatted and cut at CoverLines::lineBreak (PatternLines), for a line that is a piece of it.
template <typename FormatLine, typename CoverPieces>
std::string CoverLineText(const CoverLine& line, FormatLine&& formatLine, CoverPieces&& coverPieces) {
	if (!line.piece) return formatLine();
	const auto& pieces = coverPieces();
	return *line.piece < pieces.size() ? pieces[*line.piece] : std::string();
}
