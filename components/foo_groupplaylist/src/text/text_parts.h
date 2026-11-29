#pragma once

#include <algorithm>
#include <string>
#include <vector>

// Splits a cell's text into parts drawn in their own shade: bracketed parts, such as "(Remastered 2012)", dimmer,
// and the parts foobar2000's colour marks make dimmer or brighter.
// Standard library only, so the unit tests build without the foobar2000 SDK.

// The Default UI turns < and > written outside quotes in a pattern into these characters before it compiles the pattern
// (checked in 2.26: $len(<x>) is 3, and the marks are $char(21) and $char(22)). A < or > inside quotes or from a tag
// stays a plain character. Each mark moves the text after it one step: < dimmer, > brighter. The steps count past three
// but show three each way: after "<<<<a>b", b is still three steps dim.
constexpr char kDimMark = '\x15';
constexpr char kBrightMark = '\x16';
constexpr int kMarkSteps = 3;

// The pattern to compile for text the panel shows, with its colour marks. Quotes ' ' keep < > plain; '' is a quote.
// A line that starts with // is a comment the compiler skips, so a quote in it ("// don't") opens nothing.
inline std::string WithColorMarks(std::string pattern) {
	bool quoted = false;
	bool lineStart = true;
	for (size_t at = 0; at < pattern.size(); ++at) {
		char& c = pattern[at];
		if (lineStart && !quoted && pattern.compare(at, 2, "//") == 0) {
			at = pattern.find('\n', at);
			if (at == std::string::npos) break;
			continue;  // lineStart stays set for the next line
		}
		lineStart = c == '\n' || (lineStart && (c == ' ' || c == '\t' || c == '\r'));
		if (c == '\'') quoted = !quoted;
		else if (!quoted && c == '<') c = kDimMark;
		else if (!quoted && c == '>') c = kBrightMark;
	}
	return pattern;
}

struct TextPart {
	std::string text;
	bool dim = false;   // inside brackets
	int shade = 0;      // from the colour marks: -kMarkSteps (dimmest) to kMarkSteps (brightest)
};

// A part is dim from an opening bracket ( [ { up to and including its closing bracket. Brackets may nest.
// An opening bracket that is never closed dims the rest of the text. A closing bracket with no opening
// one is plain text. Brackets count only when splitBrackets is set. Colour marks are left out of the parts.
inline std::vector<TextPart> SplitTextParts(const std::string& text, bool splitBrackets) {
	std::vector<TextPart> parts;
	int depth = 0;
	int steps = 0;
	std::string current;
	bool currentDim = false;
	int currentShade = 0;
	const auto flush = [&] {
		if (!current.empty()) parts.push_back({ current, currentDim, currentShade });
		current.clear();
	};
	for (const char c : text) {
		if (c == kDimMark || c == kBrightMark) {
			steps += c == kBrightMark ? 1 : -1;
			const int shade = (std::clamp)(steps, -kMarkSteps, kMarkSteps);
			if (shade != currentShade) {
				flush();
				currentShade = shade;
			}
			continue;
		}
		const bool opens = splitBrackets && (c == '(' || c == '[' || c == '{');
		const bool closes = splitBrackets && (c == ')' || c == ']' || c == '}');
		if (opens && depth == 0) {
			flush();
			currentDim = true;
		}
		current += c;
		if (opens) ++depth;
		if (closes && depth > 0 && --depth == 0) {
			flush();
			currentDim = false;
		}
	}
	flush();
	return parts;
}

inline std::vector<TextPart> SplitBracketParts(const std::string& text) {
	return SplitTextParts(text, true);
}

inline bool HasBracket(const std::string& text) {
	return text.find_first_of("([{") != std::string::npos;
}

inline bool HasColorMarks(const std::string& text) {
	return text.find_first_of("\x15\x16") != std::string::npos;
}

// The text as it reads, for measuring, finding and showing it where the marks do not apply.
inline std::string WithoutColorMarks(std::string text) {
	text.erase(std::remove_if(text.begin(), text.end(), [](char c) { return c == kDimMark || c == kBrightMark; }), text.end());
	return text;
}
