#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

#include "preset_editor/chip_drop.h"

// Where chips go: those of a line in its box, and the field buttons that fit on one row.
// Standard library only, so the unit tests build without the foobar2000 SDK.

// Chips of these widths from left to right, a new row below where one would pass right. A chip wider than a row is cut to
// it. toEnd: each row ends at right rather than starting at left.
inline std::vector<ChipRect> WrapChips(const std::vector<int>& widths, int left, int right, int top, int height, int gap, bool toEnd) {
	std::vector<ChipRect> places;
	size_t rowStart = 0;
	const auto endRow = [&] {
		if (!toEnd || rowStart >= places.size()) return;
		const int shift = right - places.back().right;
		for (size_t index = rowStart; index < places.size(); ++index) {
			places[index].left += shift;
			places[index].right += shift;
		}
	};
	int x = left;
	int y = top;
	for (const int wanted : widths) {
		const int width = (std::min)(wanted, right - left);
		if (x > left && x + width > right) {
			endRow();
			rowStart = places.size();
			x = left;
			y += height + gap;
		}
		places.push_back({ x, y, x + width, y + height });
		x += width + gap;
	}
	endRow();
	return places;
}

// How many buttons of these widths, from the first, stand on one row of width room before a last button of width last,
// which always stays; last is 0 where there is none. The rest are left out from the end.
inline size_t ButtonsThatFit(const std::vector<int>& widths, int last, int gap, int room) {
	int used = last;
	for (size_t count = 0; count < widths.size(); ++count) {
		used += widths[count] + (used > 0 ? gap : 0);
		if (used > room) return count;
	}
	return widths.size();
}
