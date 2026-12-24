#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "groups/group_model.h"

// Where a drop on the panel lands, whether it moves or copies, where the line shows, and what the cursor says.
//
// libPPUI's list control assumes one playlist and one track per row. The panel has album headers and label rows, and
// the playlist tabs switch the shown playlist while a drag hovers over them. So every answer comes from here, from plain
// facts: the line (InsertIndexFromPointEx) and the release (DropPanelDrag, OnDrop) read DropAt, and the cursor of a drag
// that enters (DragDropAccept2) reads DropEffectOf. Several panels can show the same playlist: a drag from one of them
// is the same drag over each.
// Standard library only, so the unit tests build without the foobar2000 SDK.

// What a drag carries: the selected tracks, a whole album (started on an album header, or folders from Explorer), one
// section under a label row such as "Disc 2", or the tracks under a cover. All but Tracks land only at boundaries of
// their own kind.
enum class DragUnit { Tracks, Album, Section, Cover };

struct Drag {
	// Started in a GroupPlaylist panel of this foobar2000, the one it is over or another. Otherwise it comes from another
	// component's panel or another window, or is files from Explorer.
	bool fromPanel = false;
	DragUnit unit = DragUnit::Tracks;
	// Section: the label level it started on.
	size_t level = 0;
	// From a panel: the playlist it started in, its first and last selected track, and whether every track between
	// them is selected. A playlist is known by its GUID as text: its number changes when the tabs move during the drag.
	std::string playlist;
	size_t first = SIZE_MAX;
	size_t last = SIZE_MAX;
	bool oneRun = false;
	// From elsewhere: foobar2000 can read it as tracks.
	bool readable = false;
};

// The playlist the panel shows now, empty when there is none. A locked playlist (an autoplaylist, for one) may refuse
// adds or reordering.
struct ShownPlaylist {
	std::string playlist;
	bool takesAdds = true;
	bool takesReorder = true;
};

// The rows around a point, in list coordinates, as the list control lays them out.
struct DropRows {
	int y = 0;
	size_t count = 0;
	// The bottom of the last row.
	int rowsBottom = 0;
	// The row whose whole height holds y: its label lines, its track and, for a block's last row, the space below the
	// cover. A group header lies above its first row.
	size_t row = SIZE_MAX;
	int rowTop = 0;
	// The bottom of the row's label lines and track.
	int rowContentBottom = 0;
	// The top of the first row and the bottom of the last row of the items first to end.
	std::function<std::pair<int, int>(size_t first, size_t end)> span;
};

enum class DropAction { Nothing, Reorder, Copy, Insert };

struct DropResult {
	DropAction action = DropAction::Nothing;
	// Where the tracks go in the shown playlist, and where the line shows. SIZE_MAX: no line.
	size_t index = SIZE_MAX;
	// The line goes this many lines below the top of the row at index, under its group header and the label lines
	// that hold all the dragged tracks, where they will appear. Without it, under the row before index.
	std::optional<size_t> lineDown;
};

// The pinned header is no drop target of its own: it lies where the rows scroll during a drag (the top edge), so a drop
// on it takes the place just below it, the first one in sight. Client coordinates.
inline int DropPointY(int y, int rowsTop, std::optional<int> pinnedBottom) {
	return pinnedBottom && y >= rowsTop && y < *pinnedBottom ? *pinnedBottom : y;
}

// Tracks go before or after the row under the point, as the list control places them: in the lower third of its label
// lines and track, after it. An album, a section or a cover goes before or after the one under the point, by the half of
// its rows the point is in. A point above its row is on the group header there, the top of the group, for any unit.
inline size_t DropPlace(DragUnit unit, size_t level, const GroupModel& groups, const DropRows& rows) {
	if (rows.y >= rows.rowsBottom || rows.row >= rows.count) return rows.count;
	if (rows.y < rows.rowTop) return rows.row;
	if (unit == DragUnit::Tracks) return rows.y > rows.rowTop + (2 * (rows.rowContentBottom - rows.rowTop) + 1) / 3 ? rows.row + 1 : rows.row;
	if (groups.ItemCount() != rows.count) return rows.count;
	std::pair<size_t, size_t> range;
	switch (unit) {
	case DragUnit::Section: range = groups.SectionItems(rows.row, level); break;
	case DragUnit::Cover: range = groups.BlockItems(groups.BlockIndexOf(rows.row)); break;
	default: range = groups.AlbumItems(groups.AlbumIndexOf(rows.row)); break;
	}
	const auto [top, bottom] = rows.span(range.first, range.second);
	return rows.y < (top + bottom) / 2 ? range.first : range.second;
}

// The list control would draw the line under the track before index, above the album header and label lines of the
// track at index. Moved tracks go where their tags put them, so the line goes under each header and label line that
// holds all of them. Tracks from elsewhere, or after a switch to another playlist, may start a group of their own: their
// line stays under the row before.
inline std::optional<size_t> DropLineDown(const Drag& drag, bool fromShown, const GroupModel& groups, bool showsGroups, size_t index) {
	if (!fromShown || !showsGroups || index >= groups.ItemCount()) return std::nullopt;
	const auto holdsDragged = [&](std::pair<size_t, size_t> range) { return drag.first >= range.first && drag.last < range.second; };
	const std::pair<size_t, size_t> album = groups.AlbumItems(groups.AlbumIndexOf(index));
	if (album.first == index && !holdsDragged(album)) return std::nullopt;
	size_t down = 0;
	for (const GroupModel::LabelLine& line : groups.LabelLinesOf(index)) {
		if (!holdsDragged(groups.SectionItems(index, line.level))) break;
		++down;
	}
	return down;
}

// Tracks released in the playlist they came from are moved there; released in another playlist they are copied to it,
// as the Default UI playlist does. A move of one run of tracks to its own top or bottom, or inside it, changes nothing.
// A selection in several runs is gathered by any move. Where a release would do nothing, no line promises it.
inline DropResult DropAt(const Drag& drag, const ShownPlaylist& shown, const GroupModel& groups, bool showsGroups, const DropRows& rows) {
	const bool fromShown = drag.fromPanel && drag.playlist == shown.playlist;
	DropResult drop;
	drop.index = DropPlace(drag.unit, drag.level, groups, rows);
	if (fromShown && drag.oneRun && drop.index >= drag.first && drop.index <= drag.last + 1) drop.index = SIZE_MAX;
	if (shown.playlist.empty()) drop.action = DropAction::Nothing;
	else if (!drag.fromPanel) drop.action = drag.readable && shown.takesAdds ? DropAction::Insert : DropAction::Nothing;
	else if (!fromShown) drop.action = shown.takesAdds ? DropAction::Copy : DropAction::Nothing;
	else drop.action = drop.index != SIZE_MAX && shown.takesReorder ? DropAction::Reorder : DropAction::Nothing;
	if (drop.action == DropAction::Nothing) return {};
	drop.lineDown = DropLineDown(drag, fromShown, groups, showsGroups, drop.index);
	return drop;
}

enum class DropEffect { None, Move, Copy };

// The cursor. The list control asks once, as a drag enters it, and keeps that cursor for the whole visit. For its own
// drag it says Move without asking, even over another playlist, where the drop copies; a drag from a cover or from
// another panel says the same, so every drag of a panel looks alike. For a drag from elsewhere a playlist that takes no
// added tracks shows the no-drop cursor.
inline DropEffect DropEffectOf(const Drag& drag, const ShownPlaylist& shown) {
	if (drag.fromPanel) return DropEffect::Move;
	return drag.readable && shown.takesAdds ? DropEffect::Copy : DropEffect::None;
}

enum class DragStep { Continue, Cancel, ReleaseOnPanel, ReleaseElsewhere };

// The panel's own drag, each time Windows asks whether it goes on (IDropSource::QueryContinueDrag). Esc and the right
// button cancel it, as libPPUI's own drag source does, so a right-button drag ends at once. A release over the panel or
// one of its child windows is the panel's (DropAt); elsewhere the window under the pointer gets the drop if it took the
// drag. The list control's drag source would take a release anywhere inside the panel's rectangle, even over a window
// on top of it.
inline DragStep DragStepOf(bool escape, bool leftDown, bool rightDown, bool taken, bool overPanel) {
	if (escape || rightDown) return DragStep::Cancel;
	if (leftDown) return DragStep::Continue;
	if (!taken) return DragStep::Cancel;
	return overPanel ? DragStep::ReleaseOnPanel : DragStep::ReleaseElsewhere;
}
