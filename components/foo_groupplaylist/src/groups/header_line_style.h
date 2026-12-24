#pragma once

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>

// How one line of a group header is drawn: a size in percent of the header font of the settings, and bold or not. The
// typeface is always that font's. Standard library only, so the unit tests build without the foobar2000 SDK.

constexpr int kNormalHeaderLinePercent = 100;
constexpr int kSmallHeaderLinePercent = 80;
constexpr int kLargeHeaderLinePercent = 130;
constexpr int kMinHeaderLinePercent = 50;
constexpr int kMaxHeaderLinePercent = 200;

inline int ClampHeaderLinePercent(int percent) {
	return percent < kMinHeaderLinePercent ? kMinHeaderLinePercent : percent > kMaxHeaderLinePercent ? kMaxHeaderLinePercent : percent;
}

struct HeaderLineStyle {
	int percent = kNormalHeaderLinePercent;
	bool bold = false;
	bool IsPlain() const { return percent == kNormalHeaderLinePercent && !bold; }
	bool operator==(const HeaderLineStyle& other) const { return percent == other.percent && bold == other.bold; }
	bool operator!=(const HeaderLineStyle& other) const { return !(*this == other); }
};

// Saved as words, "large bold", empty for a plain line. Two sizes are saved as "small" and "large", the only ones
// versions up to 0.12 read; any other size is its number, "90%", which they read as a plain line.
inline std::string StyleText(HeaderLineStyle style) {
	std::string text = style.percent == kSmallHeaderLinePercent ? "small"
		: style.percent == kLargeHeaderLinePercent ? "large"
		: style.percent == kNormalHeaderLinePercent ? "" : std::to_string(style.percent) + "%";
	if (style.bold) text += text.empty() ? "bold" : " bold";
	return text;
}

// The number of a size word such as "90%", within the sizes a line takes; nothing for another word.
inline bool PercentOfWord(const std::string& word, int& percent) {
	if (word.size() < 2 || word.size() > 4 || word.back() != '%') return false;
	int number = 0;
	for (size_t at = 0; at + 1 < word.size(); ++at) {
		if (word[at] < '0' || word[at] > '9') return false;
		number = number * 10 + (word[at] - '0');
	}
	percent = ClampHeaderLinePercent(number);
	return true;
}

// A word it does not know, or a size given twice, makes the line plain. A number outside the sizes a line takes is
// brought to the nearest one, as a number of the settings is.
inline HeaderLineStyle StyleOfText(const std::string& text) {
	HeaderLineStyle style;
	bool sized = false;
	std::istringstream words(text);
	for (std::string word; words >> word;) {
		int percent = 0;
		if ((word == "small" || word == "large") && !sized) {
			style.percent = word == "small" ? kSmallHeaderLinePercent : kLargeHeaderLinePercent;
			sized = true;
		} else if (!sized && PercentOfWord(word, percent)) {
			style.percent = percent;
			sized = true;
		} else if (word == "bold" && !style.bold) {
			style.bold = true;
		} else {
			return {};
		}
	}
	return style;
}

// About 8 points: a line smaller than the header font never gets smaller than this, nor than the header font itself.
constexpr int kSmallestHeaderLinePixelsAt96Dpi = 11;

// The LOGFONT height of a line of this size, from the header font's (negative for the character height, positive for
// the cell height, as LOGFONT has it), in pixels at dpi. 0, the default size, stays 0.
inline long HeaderLineFontHeight(long normalHeight, int percent, int dpi) {
	if (percent == kNormalHeaderLinePercent || normalHeight == 0) return normalHeight;
	const long normal = std::labs(normalHeight);
	long pixels = std::lround(static_cast<double>(normal) * percent / 100.0);
	if (percent < kNormalHeaderLinePercent) {
		const long smallest = std::lround(static_cast<double>(kSmallestHeaderLinePixelsAt96Dpi) * dpi / 96.0);
		pixels = (std::min)(normal, (std::max)(pixels, smallest));
	}
	return normalHeight < 0 ? -pixels : pixels;
}

// Bold adds weight to the header font; a font as heavy already stays as it is.
inline long HeaderLineFontWeight(long normalWeight, bool bold) {
	constexpr long kBold = 700;
	return bold ? (std::max)(normalWeight, kBold) : normalWeight;
}
