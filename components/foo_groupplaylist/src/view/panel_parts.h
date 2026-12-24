#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "groups/group_model.h"

// What lies under a point of the panel, and which part wins where parts overlap.
//
// The list control knows rows, one per track, and group headers. Around them the panel draws the pinned header over the
// top rows, the cover and info columns beside the tracks of a block (the block's last row reaches down to the bottom of
// its cover), and label rows above a track inside that track's row. Every click, menu, drag, tooltip and star asks
// PartAt here, so the parts win in one order:
//   1. the pinned header, over whatever row it hides;
//   2. a group header;
//   3. the cover column, across the whole height of its block's rows, label rows included: the picture, or the empty
//      space around it;
//   4. the info column, across the same height; beside a label row it carries that row's level, as label rows run
//      across the whole row for selecting (only the cover column takes a press away from them);
//   5. a label row, then the track row below it, over the track columns;
//   6. the rest of a row's height: below a block's last track row, or right of the last column.
// Standard library only, so the unit tests build without the foobar2000 SDK.

enum class PanelPartKind {
	Nothing,       // no row and no header: below the last row, or an empty list
	PinnedHeader,
	GroupHeader,
	CoverPicture,
	CoverColumn,   // the cover column outside the picture, or of a block without a cover
	InfoColumn,
	LabelLine,
	TrackCell,
	RowSpace,      // inside a row's height, on none of its parts
};

struct PanelPart {
	PanelPartKind kind = PanelPartKind::Nothing;
	// Headers: the first item of the group. Every other part but Nothing: the item of the row.
	size_t item = SIZE_MAX;
	// LabelLine: its level. InfoColumn: the level of the label row beside it, SIZE_MAX beside the track row or below.
	size_t level = SIZE_MAX;
	// TrackCell: the list column.
	size_t column = SIZE_MAX;
};

// Client x from left up to, not including, right. Empty for a hidden column.
struct PartSpan {
	int left = 0;
	int right = 0;
	bool Holds(int x) const { return x >= left && x < right; }
};

struct PartRect {
	int left = 0;
	int top = 0;
	int right = 0;
	int bottom = 0;
	bool Holds(int x, int y) const { return x >= left && x < right && y >= top && y < bottom; }
};

// The panel around one point, in client coordinates, as the list control lays it out.
struct PartLayout {
	int x = 0;
	int y = 0;
	// The top of the rows, below the column titles.
	int top = 0;
	struct Pinned {
		size_t firstItem;
		int bottom;
	};
	std::optional<Pinned> pinned;
	// The first item of the group whose header holds the point, as the list control finds it.
	std::optional<size_t> groupHeader;
	// The row whose whole height holds the point: from its top, one line per label row, the track row, then down to
	// bottom (the space below a block's last row).
	struct Row {
		size_t item;
		int top;
		int bottom;
		int lineHeight;
		std::span<const GroupModel::LabelLine> labels;
	};
	std::optional<Row> row;
	PartSpan cover;
	PartSpan info;
	// Each list column with a width, the cover and info columns among them.
	struct Column {
		size_t column;
		PartSpan span;
	};
	std::vector<Column> columns;
	// The picture of the cover of the row's block, when it has one.
	std::optional<PartRect> coverPicture;
};

inline PanelPart PartAt(const PartLayout& at) {
	using K = PanelPartKind;
	if (at.pinned && at.y >= at.top && at.y < at.pinned->bottom) return { K::PinnedHeader, at.pinned->firstItem };
	if (at.groupHeader) return { K::GroupHeader, *at.groupHeader };
	if (!at.row || at.y < at.row->top || at.y >= at.row->bottom || at.row->lineHeight <= 0) return {};
	const PartLayout::Row& row = *at.row;
	if (at.cover.Holds(at.x)) return { at.coverPicture && at.coverPicture->Holds(at.x, at.y) ? K::CoverPicture : K::CoverColumn, row.item };
	const size_t line = static_cast<size_t>((at.y - row.top) / row.lineHeight);
	const size_t level = line < row.labels.size() ? row.labels[line].level : SIZE_MAX;
	if (at.info.Holds(at.x)) return { K::InfoColumn, row.item, level };
	for (const PartLayout::Column& column : at.columns) {
		if (!column.span.Holds(at.x)) continue;
		if (level != SIZE_MAX) return { K::LabelLine, row.item, level };
		if (line == row.labels.size()) return { K::TrackCell, row.item, SIZE_MAX, column.column };
		break;
	}
	return { K::RowSpace, row.item };
}

// The label level a press or a right click on the part takes the section of: a label row, or the info column beside one.
inline std::optional<size_t> SectionLevelOf(const PanelPart& part) {
	if (part.level == SIZE_MAX) return std::nullopt;
	if (part.kind != PanelPartKind::LabelLine && part.kind != PanelPartKind::InfoColumn) return std::nullopt;
	return part.level;
}

inline bool IsCoverColumn(const PanelPart& part) {
	return part.kind == PanelPartKind::CoverPicture || part.kind == PanelPartKind::CoverColumn;
}

// Items first to first + count.
struct RowRange {
	size_t first = 0;
	size_t count = 0;
};

// Where a row shows its labels and its track, top down, without the space below a block's last track.
struct RowExtent {
	int top = 0;
	int bottom = 0;
};

// The tracks a selection box takes: those whose row it touches, from boxTop down to boxBottom, both included.
// The list control finds the rows at the box's top and bottom edges by their whole height, as found here, with
// firstRow and lastRow the rows at the ends of found. A block's last row reaches down to the bottom of its cover and a
// group's first row up to its group header, so the empty space beside a cover, or a group header, would take a track.
inline RowRange BandRows(int boxTop, int boxBottom, RowRange found, RowExtent firstRow, RowExtent lastRow) {
	if (found.count > 0 && boxTop >= firstRow.bottom) {
		++found.first;
		--found.count;
	}
	if (found.count > 0 && boxBottom < lastRow.top) --found.count;
	return found;
}
