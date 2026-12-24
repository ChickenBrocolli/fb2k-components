#pragma once

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <vector>

// One line of a group header or a label row: its text from the left, and the tracks and length of its group or section
// (the summary) at the right end. Painting and the tooltip both split the line here, so a tooltip shows exactly when
// the painted text ends in "…" or runs past the window. Standard library only, for the unit tests.

// Client x from left up to, not including, right.
struct LineSpan {
	int left = 0;
	int right = 0;
};

struct HeaderLineSpans {
	LineSpan summary;  // empty without a summary
	LineSpan text;
	bool summaryCut = false;
};

// The narrowest right end still drawn when it is cut: a few characters and "…". Measured in the summary's font.
inline constexpr const wchar_t* kShortestRightEnd = L"000…";

// The widths the line's two parts take drawn whole. summary: 0 without one. shortestSummary: kShortestRightEnd's.
struct HeaderLineWidths {
	int text = 0;
	int summary = 0;
	int shortestSummary = 0;
};

// line: where the line's text may go. The line spans every column and can run past the window, so the summary stays
// edge in from the window's right side. The text stops gap before the summary, or without one where the line ends, so
// cut text ends in "…" in sight. When both do not fit, the title matters more: it gets the width it needs, up to at
// least half the line in sight, and the summary what is left, cut with "…" at its end. With less left than
// shortestSummary, the summary is left out. summaryCut: the summary's place is narrower than the summary.
inline HeaderLineSpans SplitHeaderLine(LineSpan line, int clientRight, HeaderLineWidths widths, int edge, int gap) {
	const int right = (std::min)(line.right, clientRight - edge);
	int summaryWidth = widths.summary;
	if (summaryWidth > 0 && widths.text + gap + summaryWidth > right - line.left) {
		const int room = (std::max)(0, right - line.left);
		const int textWidth = (std::max)(room - gap - summaryWidth, (std::min)(widths.text, room / 2));
		summaryWidth = room - gap - textWidth;
		if (summaryWidth < (std::min)(widths.summary, widths.shortestSummary)) summaryWidth = 0;
	}
	if (summaryWidth <= 0) {
		const int textRight = line.right > clientRight ? (std::max)(line.left, clientRight - edge) : line.right;
		return { { textRight, textRight }, { line.left, textRight }, false };
	}
	LineSpan summary;
	summary.right = right;
	summary.left = (std::max)(line.left, summary.right - summaryWidth);
	return { summary, { line.left, summary.left - gap }, summary.right - summary.left < widths.summary };
}

// Whether text of this width, drawn from the left of its span, is cut: by the span's end or by the window's.
inline bool TextCutOff(int textWidth, LineSpan text, int clientRight) {
	return text.left + textWidth > (std::min)(text.right, clientRight);
}

// A header line to lay out: the text cell of its font, and whether it holds a right end.
struct HeaderLineCell {
	int height = 0;
	bool holdsEnd = false;
};

// How tall each line of a group header is: its font's text cell (cells) and padding, as the list control makes its one
// header height. A line that holds a right end is no shorter than a plain line (plain: its text cell), which has room for
// the end. A line's text, its rule and its right end are all centred in this height, so they stay level whatever the
// line's size.
inline std::vector<int> HeaderLineHeights(const std::vector<HeaderLineCell>& cells, int plain, int padding) {
	std::vector<int> heights;
	for (const HeaderLineCell& cell : cells) heights.push_back((cell.holdsEnd ? (std::max)(cell.height, plain) : cell.height) + padding);
	return heights;
}

inline int HeaderLinesHeight(const std::vector<int>& heights) {
	return std::accumulate(heights.begin(), heights.end(), 0);
}

// The line at y, counted from the top of the first line; the first above it and the last below it.
inline size_t HeaderLineAt(const std::vector<int>& heights, int y) {
	size_t line = 0;
	for (int top = 0; line + 1 < heights.size() && y >= top + heights[line]; ++line) top += heights[line];
	return line;
}
