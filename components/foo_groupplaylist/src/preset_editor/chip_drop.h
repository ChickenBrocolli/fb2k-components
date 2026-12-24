#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "preset_editor/preset_lines.h"
#include "text/pattern_chips.h"

// Where a dragged chip (ChipDropAt) or a row dragged by its grip (RowDropAt) goes, in the preset editor's Visual view and
// on the Columns page. The mark shown during a drag and the drop itself read the same answer.
// Standard library only, so the unit tests build without the foobar2000 SDK.

struct ChipRect {
	int left = 0;
	int top = 0;
	int right = 0;
	int bottom = 0;
};

// Where the last layout put a line that chips can be dropped on: a box of the open row, or a closed row.
struct ChipTarget {
	size_t line = 0;
	// Whether a new text with a | goes in: one breaks a cover text line in two (CoverLinesOfLine).
	bool takesBar = true;
	// Edited as its pattern: a chip among the letters would break it.
	bool inCode = false;
	ChipRect place;
	// How many chips the line has, and where they are; a closed row draws none.
	size_t chipCount = 0;
	std::vector<ChipRect> chips;
	// A closed row, which opens while a chip rests on it (drag_open.h).
	bool closed = false;
};

// A drop goes in this line, before its chip at place (the number of its chips: after the last).
struct ChipDrop {
	size_t line = SIZE_MAX;
	size_t place = 0;

	bool operator==(const ChipDrop&) const = default;
};

struct ChipSpot {
	size_t line = SIZE_MAX;
	size_t chip = 0;

	bool operator==(const ChipSpot&) const = default;
};

// Whether a line that takes no new | takes this chip.
inline bool TakesChip(bool takesBar, const PatternChip& chip) {
	return takesBar || chip.kind != PatternChip::Kind::Text || chip.text.find('|') == std::string::npos;
}

// The place among the wrapped chips of a box: before the first chip of the point's row whose middle is right of the point.
// A row reaches a little below its chips. A closed row has no chip rects, so it takes a chip after its last.
inline size_t PlaceAmongChips(const ChipTarget& target, int x, int y) {
	for (size_t index = 0; index < target.chips.size(); ++index) {
		const ChipRect& chip = target.chips[index];
		const bool sameRow = y >= chip.top && y < chip.bottom + (chip.bottom - chip.top) / 3;
		if (y < chip.top || (sameRow && x < (chip.left + chip.right) / 2)) return index;
	}
	return target.chipCount;
}

// Where chip goes when it is let go at the point; nothing off every target and on one that does not take it. from: the
// line the chip was dragged out of, which always takes it back; nothing for a field button.
inline std::optional<ChipDrop> ChipDropAt(const std::vector<ChipTarget>& targets, int x, int y, const PatternChip& chip, std::optional<size_t> from) {
	for (const ChipTarget& target : targets) {
		const ChipRect& place = target.place;
		if (x < place.left || x >= place.right || y < place.top || y >= place.bottom) continue;
		if (target.inCode || (target.line != from && !TakesChip(target.takesBar, chip))) return std::nullopt;
		return ChipDrop{ target.line, PlaceAmongChips(target, x, y) };
	}
	return std::nullopt;
}

// The line the drop goes in, when it is a closed row.
inline std::optional<size_t> ClosedLineOf(const std::vector<ChipTarget>& targets, const std::optional<ChipDrop>& drop) {
	if (!drop) return std::nullopt;
	const auto target = std::find_if(targets.begin(), targets.end(), [&](const ChipTarget& each) { return each.line == drop->line; });
	return target != targets.end() && target->closed ? std::optional<size_t>(drop->line) : std::nullopt;
}

// Writes the chips as the pattern. Gives back where the selected chip is in the pattern as it reads back, where a text
// chip put beside another joins it.
inline std::optional<size_t> WriteChips(std::string& pattern, const std::vector<PatternChip>& chips, std::optional<size_t> selected) {
	pattern = PatternOfChips(chips);
	return selected && *selected < chips.size() ? ChipAfterReading(chips, *selected) : std::nullopt;
}

// Puts chips in the pattern before its chip at place (past the last: at the end), and gives back where the last of them is.
inline std::optional<size_t> PutChips(std::string& pattern, size_t place, std::vector<PatternChip> added) {
	std::vector<PatternChip> chips = ChipsOfPattern(pattern);
	place = (std::min)(place, chips.size());
	const size_t count = added.size();
	chips.insert(chips.begin() + static_cast<std::ptrdiff_t>(place), std::make_move_iterator(added.begin()), std::make_move_iterator(added.end()));
	return WriteChips(pattern, chips, place + count - 1);
}

// Moves a chip to the place, in its own pattern (to is from) or another, and gives back where it is then.
inline std::optional<size_t> MoveChip(std::string& from, size_t chip, std::string& to, size_t place) {
	std::vector<PatternChip> chips = ChipsOfPattern(from);
	PatternChip moved = std::move(chips[chip]);
	chips.erase(chips.begin() + static_cast<std::ptrdiff_t>(chip));
	if (&to != &from) {
		WriteChips(from, chips, std::nullopt);
		return PutChips(to, place, { std::move(moved) });
	}
	// Among the chips as they were, before the texts on either side of the moved one join.
	const size_t at = place > chip ? place - 1 : place;
	chips.insert(chips.begin() + static_cast<std::ptrdiff_t>(at), std::move(moved));
	return WriteChips(from, chips, at);
}

// The line that the dragged row of line from goes before when it is let go at the point: the first of its kind whose
// middle is below the point, or the end of the kind. Nothing farther than half above or below the rows of its kind.
// rows: where the last layout put the rows. half: half the height of a closed row; an open, taller row has its middle
// there too.
inline std::optional<size_t> RowDropAt(const std::vector<std::pair<size_t, ChipRect>>& rows, const std::vector<PresetLine>& lines, size_t from, int x, int y, int half) {
	if (from >= lines.size()) return std::nullopt;
	std::optional<ChipRect> all;
	std::optional<size_t> before;
	size_t last = from;
	for (const auto& [index, place] : rows) {
		if (index >= lines.size() || lines[index].kind != lines[from].kind) continue;
		last = (std::max)(last, index);
		if (!all) all = place;
		all->top = (std::min)(all->top, place.top);
		all->bottom = (std::max)(all->bottom, place.bottom);
		if (!before && y < place.top + (std::min)(place.bottom - place.top, 2 * half) / 2) before = index;
	}
	if (!all || x < all->left || x >= all->right || y < all->top - half || y >= all->bottom + half) return std::nullopt;
	return before ? *before : last + LinesMovedWith(lines, last);
}
