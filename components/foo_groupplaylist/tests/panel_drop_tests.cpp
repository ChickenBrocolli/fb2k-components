#include <optional>
#include <vector>

#include "check.h"
#include "view/panel_drop.h"

namespace {

using A = DropAction;
constexpr size_t kNone = SIZE_MAX;
const std::string kPlaylist = "{A}";
const std::string kOther = "{B}";

// Two albums as the panel lays them out, in list coordinates, with a line height of 20 and headers of 40:
//   0-40    album A's header
//   40-80   "Disc 1" above track 0, then track 0
//   80-100  track 1
//   100-140 "Disc 2" above track 2, then track 2; the row reaches down to 200 for the cover of A
//   200-240 album B's header
//   240-260 track 3
//   260-280 track 4; the row reaches down to 330 for the cover of B
struct Panel {
	GroupModel groups;
	std::vector<int> tops = { 40, 80, 100, 240, 260 };
	std::vector<int> contentBottoms = { 80, 100, 140, 260, 280 };
	std::vector<int> bottoms = { 80, 100, 200, 260, 330 };
	bool showsGroups = true;
	ShownPlaylist shown{ kPlaylist, true, true };

	Panel() { groups.Rebuild({ "A", "A", "A", "B", "B" }, { "a", "a", "a", "b", "b" }, { { "Disc 1", "Disc 1", "Disc 2", "", "" } }); }

	DropRows RowsAt(int y) const {
		DropRows rows;
		rows.y = y;
		rows.count = tops.size();
		rows.rowsBottom = bottoms.back();
		rows.row = rows.count;
		for (size_t item = 0; item < rows.count && rows.row == rows.count; ++item) {
			if (y < bottoms[item]) rows.row = item;
		}
		if (rows.row < rows.count) {
			rows.rowTop = tops[rows.row];
			rows.rowContentBottom = contentBottoms[rows.row];
		}
		rows.span = [this](size_t first, size_t end) { return std::make_pair(tops[first], bottoms[end - 1]); };
		return rows;
	}

	DropResult At(const Drag& drag, int y) const { return DropAt(drag, shown, groups, showsGroups, RowsAt(y)); }
};

// A drag of first to last from the playlist the panel shows, started in this GroupPlaylist panel or in another one.
Drag Own(size_t first, size_t last, DragUnit unit = DragUnit::Tracks, bool oneRun = true, size_t level = 0) {
	Drag drag;
	drag.fromPanel = true;
	drag.playlist = kPlaylist;
	drag.unit = unit;
	drag.level = level;
	drag.first = first;
	drag.last = last;
	drag.oneRun = oneRun;
	return drag;
}

// Tracks from another component's panel or another window, or files from Explorer; folders are albums.
Drag Outside(DragUnit unit = DragUnit::Tracks, bool readable = true) {
	Drag drag;
	drag.unit = unit;
	drag.readable = readable;
	return drag;
}

bool Is(const DropResult& drop, A action, size_t index, std::optional<size_t> lineDown = std::nullopt) {
	return drop.action == action && drop.index == index && drop.lineDown == lineDown;
}

void AMovedTrackGoesBeforeOrAfterTheRowUnderIt() {
	const Panel panel;
	// The lower third of a row's labels and track is after it.
	CHECK(Is(panel.At(Own(1, 1), 262), A::Reorder, 4, 0));
	CHECK(Is(panel.At(Own(1, 1), 275), A::Reorder, 5));
	// Above track 0 in its own album and section: the line goes under the header and "Disc 1", where it will show.
	CHECK(Is(panel.At(Own(1, 1), 45), A::Reorder, 0, 1));
	CHECK(Is(panel.At(Own(1, 1), 67), A::Reorder, 0, 1));
	CHECK(panel.At(Outside(), 68).index == 1);
}

// A line there would promise a move, and the release would make an undo step that changes nothing.
void NoLineWhereAMoveChangesNothing() {
	const Panel panel;
	CHECK(Is(panel.At(Own(1, 1), 85), A::Nothing, kNone));
	CHECK(Is(panel.At(Own(1, 1), 95), A::Nothing, kNone));
	CHECK(Is(panel.At(Own(1, 1), 105), A::Nothing, kNone));
	CHECK(Is(panel.At(Own(1, 1), 130), A::Reorder, 3));
	// Several tracks in one run.
	CHECK(Is(panel.At(Own(0, 1), 45), A::Nothing, kNone));
	CHECK(Is(panel.At(Own(0, 1), 105), A::Nothing, kNone));
	CHECK(Is(panel.At(Own(0, 1), 245), A::Reorder, 3));
}

void ASelectionInSeveralRunsIsGatheredAnywhere() {
	const Panel panel;
	CHECK(Is(panel.At(Own(0, 2, DragUnit::Tracks, false), 85), A::Reorder, 1, 0));
	CHECK(Is(panel.At(Own(0, 2, DragUnit::Tracks, false), 45), A::Reorder, 0, 0));
}

void AWholeAlbumLandsOnlyAtAlbumBoundaries() {
	const Panel panel;
	const Drag albumA = Own(0, 2, DragUnit::Album);
	CHECK(Is(panel.At(albumA, 10), A::Nothing, kNone));
	CHECK(Is(panel.At(albumA, 119), A::Nothing, kNone));
	CHECK(Is(panel.At(albumA, 250), A::Nothing, kNone));
	CHECK(Is(panel.At(albumA, 300), A::Reorder, 5));
	const Drag albumB = Own(3, 4, DragUnit::Album);
	// Before album A, above its header: the line stays at the top.
	CHECK(Is(panel.At(albumB, 10), A::Reorder, 0));
	CHECK(Is(panel.At(albumB, 90), A::Reorder, 0));
	CHECK(Is(panel.At(albumB, 125), A::Nothing, kNone));
}

void ASectionLandsAtSectionBoundaries() {
	const Panel panel;
	const Drag disc2 = Own(2, 2, DragUnit::Section);
	// Before "Disc 1": under album A's header, which holds it, above "Disc 1", which does not.
	CHECK(Is(panel.At(disc2, 50), A::Reorder, 0, 0));
	CHECK(Is(panel.At(disc2, 85), A::Nothing, kNone));
	// The halves are of the section's whole height, 40 to 100, down to the bottom of its last track. That track is a
	// plain row, whose height the list control gives as -1.
	CHECK(Is(panel.At(disc2, 69), A::Reorder, 0, 0));
	CHECK(Is(panel.At(disc2, 70), A::Nothing, kNone));
	const Drag disc1 = Own(0, 1, DragUnit::Section);
	CHECK(Is(panel.At(disc1, 190), A::Reorder, 3));
	CHECK(Is(panel.At(disc1, 110), A::Nothing, kNone));
}

void ACoverLandsAtCoverBoundaries() {
	const Panel panel;
	const Drag coverB = Own(3, 4, DragUnit::Cover);
	CHECK(Is(panel.At(coverB, 60), A::Reorder, 0));
	CHECK(Is(panel.At(coverB, 150), A::Nothing, kNone));
	// The empty space below a cover is the lower half of the block.
	CHECK(Is(panel.At(Own(0, 0, DragUnit::Cover), 320), A::Reorder, 5));
}

void TracksDroppedBelowACoverGoAfterItsLastTrack() {
	const Panel panel;
	CHECK(Is(panel.At(Outside(), 150), A::Insert, 3));
	CHECK(Is(panel.At(Outside(), 199), A::Insert, 3));
	CHECK(Is(panel.At(Own(0, 0), 199), A::Reorder, 3));
}

void ADropOnAGroupHeaderGoesBeforeItsGroup() {
	const Panel panel;
	CHECK(Is(panel.At(Outside(), 210), A::Insert, 3));
	// Into album B: the line stays above B's header, since the track will show in B.
	CHECK(Is(panel.At(Own(1, 1), 210), A::Reorder, 3));
	// Track 4 to the top of its own album: under B's header.
	CHECK(Is(panel.At(Own(4, 4), 210), A::Reorder, 3, 0));
	CHECK(Is(panel.At(Own(3, 3), 10), A::Reorder, 0));
	CHECK(Is(panel.At(Own(3, 4, DragUnit::Album), 210), A::Nothing, kNone));
	CHECK(Is(panel.At(Own(0, 2, DragUnit::Cover), 210), A::Nothing, kNone));
	// Right of the last column the list control finds no group header, but the height alone tells which header it is.
	CHECK(Is(panel.At(Own(0, 0, DragUnit::Album), 210), A::Reorder, 3));
	CHECK(Is(panel.At(Outside(DragUnit::Album), 210), A::Insert, 3));
	// Over the column titles, with the list at its top, the point is above the first row.
	CHECK(Is(panel.At(Outside(DragUnit::Album), -5), A::Insert, 0));
}

void ALabelRowIsTheTopOfItsTrackRow() {
	const Panel panel;
	CHECK(Is(panel.At(Outside(), 105), A::Insert, 2));
	// Track 0 does not belong under "Disc 2": the line stays above it.
	CHECK(Is(panel.At(Own(0, 0), 105), A::Reorder, 2, 0));
	// Track 2 before track 0: under album A's header, above "Disc 1".
	CHECK(Is(panel.At(Own(2, 2), 45), A::Reorder, 0, 0));
}

void TheEndOfTheList() {
	const Panel panel;
	CHECK(Is(panel.At(Outside(), 340), A::Insert, 5));
	CHECK(Is(panel.At(Own(1, 1), 340), A::Reorder, 5));
	CHECK(Is(panel.At(Own(3, 4), 340), A::Nothing, kNone));
	CHECK(Is(panel.At(Own(3, 4, DragUnit::Album), 340), A::Nothing, kNone));
}

void TracksFromElsewhereAreInserted() {
	const Panel panel;
	// Their line stays where the list control puts it: they may start a group of their own.
	CHECK(Is(panel.At(Outside(), 85), A::Insert, 1));
	CHECK(Is(panel.At(Outside(), 45), A::Insert, 0));
	CHECK(DropEffectOf(Outside(), panel.shown) == DropEffect::Copy);
	CHECK(panel.At(Outside(DragUnit::Tracks, false), 85).action == A::Nothing);
	CHECK(DropEffectOf(Outside(DragUnit::Tracks, false), panel.shown) == DropEffect::None);
}

// Two panels can show one playlist. A drag from the other panel must not be taken for tracks from elsewhere, which would
// insert the tracks again.
void ADragBetweenTwoPanelsMovesWithinAPlaylistAndCopiesToAnother() {
	Panel second;
	const Drag albumB = Own(3, 4, DragUnit::Album);
	CHECK(Is(second.At(albumB, 90), A::Reorder, 0));
	CHECK(Is(second.At(albumB, 250), A::Nothing, kNone));
	CHECK(DropEffectOf(albumB, second.shown) == DropEffect::Move);
	CHECK(Is(second.At(Outside(), 90), A::Insert, 1));
	CHECK(DropEffectOf(Outside(), second.shown) == DropEffect::Copy);
	second.shown.playlist = kOther;
	CHECK(Is(second.At(albumB, 90), A::Copy, 0));
	CHECK(Is(second.At(albumB, 250), A::Copy, 3));
}

void FoldersFromExplorerLandAtAlbumBoundaries() {
	const Panel panel;
	CHECK(Is(panel.At(Outside(DragUnit::Album), 105), A::Insert, 0));
	CHECK(Is(panel.At(Outside(DragUnit::Album), 150), A::Insert, 3));
	CHECK(Is(panel.At(Outside(DragUnit::Album), 210), A::Insert, 3));
}

// Dragged over another playlist's tab, the tracks are released in the list that tab then shows.
void AfterASwitchToAnotherPlaylistTheTracksAreCopied() {
	Panel panel;
	panel.shown.playlist = kOther;
	// No move happens there, so the place next to the tracks' old rows is a place like any other.
	CHECK(Is(panel.At(Own(1, 1), 85), A::Copy, 1));
	CHECK(Is(panel.At(Own(1, 1), 45), A::Copy, 0));
	CHECK(Is(panel.At(Own(3, 4, DragUnit::Album), 10), A::Copy, 0));
	// Deliberate: the cursor still says Move.
	CHECK(DropEffectOf(Own(1, 1), panel.shown) == DropEffect::Move);
	panel.shown.playlist.clear();
	CHECK(Is(panel.At(Own(1, 1), 85), A::Nothing, kNone));
}

// Without groups there is one album, one block and no labels.
void WithoutGroups() {
	Panel panel;
	panel.groups.Rebuild({ "", "", "", "", "" }, { "", "", "", "", "" });
	panel.showsGroups = false;
	panel.tops = { 0, 20, 40, 60, 80 };
	panel.contentBottoms = { 20, 40, 60, 80, 100 };
	panel.bottoms = panel.contentBottoms;
	CHECK(Is(panel.At(Own(1, 1), 50), A::Nothing, kNone));
	CHECK(Is(panel.At(Own(1, 1), 70), A::Reorder, 3));
	CHECK(Is(panel.At(Own(1, 1), 5), A::Reorder, 0));
	CHECK(Is(panel.At(Outside(), 70), A::Insert, 3));
	// Present behaviour: a folder from Explorer goes before or after the one album, the whole playlist.
	CHECK(Is(panel.At(Outside(DragUnit::Album), 30), A::Insert, 0));
	CHECK(Is(panel.At(Outside(DragUnit::Album), 70), A::Insert, 5));
}

void LockedAndAutoplaylists() {
	Panel panel;
	// An autoplaylist takes no added tracks: no cursor, no line, nothing.
	panel.shown.takesAdds = false;
	CHECK(DropEffectOf(Outside(), panel.shown) == DropEffect::None);
	CHECK(Is(panel.At(Outside(), 85), A::Nothing, kNone));
	// It may still take a reorder.
	CHECK(Is(panel.At(Own(1, 1), 130), A::Reorder, 3));
	// Tracks taken to it from another playlist: no line either.
	panel.shown.playlist = kOther;
	CHECK(Is(panel.At(Own(1, 1), 85), A::Nothing, kNone));
	// A playlist that refuses reordering: no line, as the release would do nothing.
	panel.shown = ShownPlaylist{ kPlaylist, true, false };
	CHECK(Is(panel.At(Own(1, 1), 130), A::Nothing, kNone));
}

// Esc and the right button cancel, so a right-button drag ends at once, as libPPUI's own drags do.
void TheRightButtonAndEscCancelADrag() {
	CHECK(DragStepOf(false, false, true, true, true) == DragStep::Cancel);
	CHECK(DragStepOf(false, true, true, true, true) == DragStep::Cancel);
	CHECK(DragStepOf(true, true, false, true, true) == DragStep::Cancel);
	CHECK(DragStepOf(false, true, false, true, true) == DragStep::Continue);
}

// A release over a window on top of the panel is not a drop on the panel.
void AReleaseOverThePanelIsThePanels() {
	CHECK(DragStepOf(false, false, false, true, true) == DragStep::ReleaseOnPanel);
	CHECK(DragStepOf(false, false, false, true, false) == DragStep::ReleaseElsewhere);
	CHECK(DragStepOf(false, false, false, false, true) == DragStep::Cancel);
}

// The rows under the pinned header are hidden, so a drop there cannot mean one of them.
void ADropOnThePinnedHeaderGoesJustBelowIt() {
	CHECK(DropPointY(50, 0, 60) == 60);
	CHECK(DropPointY(0, 0, 60) == 60);
	// Below it, above the rows (over the column titles), and with no pinned header, the point stays.
	CHECK(DropPointY(60, 0, 60) == 60);
	CHECK(DropPointY(70, 0, 60) == 70);
	CHECK(DropPointY(50, 55, 60) == 50);
	CHECK(DropPointY(50, 0, std::nullopt) == 50);
	// Album A's header pinned over the top of the view down to 60: the drop goes where the line is, before track 0.
	const Panel panel;
	CHECK(Is(panel.At(Own(1, 1), DropPointY(20, 0, 60)), A::Reorder, 0, 1));
}

} // namespace

void RunPanelDropTests() {
	AMovedTrackGoesBeforeOrAfterTheRowUnderIt();
	NoLineWhereAMoveChangesNothing();
	ASelectionInSeveralRunsIsGatheredAnywhere();
	AWholeAlbumLandsOnlyAtAlbumBoundaries();
	ASectionLandsAtSectionBoundaries();
	ACoverLandsAtCoverBoundaries();
	TracksDroppedBelowACoverGoAfterItsLastTrack();
	ADropOnAGroupHeaderGoesBeforeItsGroup();
	ALabelRowIsTheTopOfItsTrackRow();
	TheEndOfTheList();
	TracksFromElsewhereAreInserted();
	ADragBetweenTwoPanelsMovesWithinAPlaylistAndCopiesToAnother();
	FoldersFromExplorerLandAtAlbumBoundaries();
	AfterASwitchToAnotherPlaylistTheTracksAreCopied();
	WithoutGroups();
	LockedAndAutoplaylists();
	TheRightButtonAndEscCancelADrag();
	AReleaseOverThePanelIsThePanels();
	ADropOnThePinnedHeaderGoesJustBelowIt();
}
