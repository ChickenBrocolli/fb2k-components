#include <optional>
#include <string>
#include <vector>

#include "check.h"
#include "view/panel_parts.h"

namespace {

using K = PanelPartKind;
typedef std::vector<std::string> Keys;

constexpr int kLine = 20;
constexpr size_t kCover = 0;
constexpr size_t kInfo = 1;
constexpr size_t kNumber = 2;
constexpr size_t kTitle = 3;
constexpr size_t kDuration = 4;

// x of the columns: cover, info, then the track columns. Right of 560 is past the last column.
constexpr int kCoverX = 50;
constexpr int kInfoX = 150;
constexpr int kTitleX = 300;
constexpr int kDurationX = 520;
constexpr int kPastColumnsX = 600;

// One album of three tracks in one cover block, as the panel lays it out with the view at the top:
//   0-44    the album header
//   44-64   "Disc 1" above track 0, then track 0 to 84
//   84-104  track 1
//   104-124 "Disc 2" above track 2, then track 2 to 144; the block's last row reaches down to 220 for the cover
// The cover picture is drawn from 52 to 136.
struct Panel {
	GroupModel model;
	std::vector<int> rowTops = { 44, 84, 104 };
	int rowsBottom = 220;
	std::optional<PartLayout::Pinned> pinned;

	Panel() { model.Rebuild({ "A", "A", "A" }, { "x", "x", "x" }, { { "Disc 1", "Disc 1", "Disc 2" } }); }

	PartLayout At(int x, int y) const {
		PartLayout at;
		at.x = x;
		at.y = y;
		at.pinned = pinned;
		if (y < rowTops[0]) at.groupHeader = 0;
		for (size_t item = 0; item < rowTops.size(); ++item) {
			const int bottom = item + 1 < rowTops.size() ? rowTops[item + 1] : rowsBottom;
			if (y >= rowTops[item] && y < bottom) at.row = PartLayout::Row{ item, rowTops[item], bottom, kLine, model.LabelLinesOf(item) };
		}
		at.cover = { 0, 100 };
		at.info = { 100, 200 };
		at.columns = { { kCover, at.cover }, { kInfo, at.info }, { kNumber, { 200, 240 } }, { kTitle, { 240, 500 } }, { kDuration, { 500, 560 } } };
		at.coverPicture = PartRect{ 8, 52, 92, 136 };
		return at;
	}

	PanelPart PartAt(int x, int y) const { return ::PartAt(At(x, y)); }
};

bool Is(const PanelPart& part, K kind, size_t item) { return part.kind == kind && part.item == item; }

void AGroupHeaderIsItsGroupAcrossTheWholeWidth() {
	const Panel panel;
	CHECK(Is(panel.PartAt(kTitleX, 10), K::GroupHeader, 0));
	CHECK(Is(panel.PartAt(kCoverX, 10), K::GroupHeader, 0));
	CHECK(Is(panel.PartAt(kInfoX, 10), K::GroupHeader, 0));
}

void ATrackCellIsTheTrackRowUnderItsLabels() {
	const Panel panel;
	const PanelPart part = panel.PartAt(kDurationX, 70);
	CHECK(Is(part, K::TrackCell, 0));
	CHECK(part.column == kDuration);
	CHECK(panel.PartAt(kTitleX, 90).column == kTitle);
	CHECK(Is(panel.PartAt(kTitleX, 90), K::TrackCell, 1));
	CHECK(Is(panel.PartAt(kTitleX, 130), K::TrackCell, 2));
}

// The list control's row includes its label rows, but a click on "Disc 2" over the Duration column of the playing track
// must not switch between time played and time left.
void ALabelRowOverTheDurationColumnIsNoTrackCell() {
	const Panel panel;
	const PanelPart part = panel.PartAt(kDurationX, 110);
	CHECK(Is(part, K::LabelLine, 2));
	CHECK(part.level == 0);
	CHECK(part.column == SIZE_MAX);
	CHECK(Is(panel.PartAt(kTitleX, 50), K::LabelLine, 0));
}

void TheCoverColumnTakesLabelRowsAndTheSpaceBelowTheTracks() {
	const Panel panel;
	CHECK(Is(panel.PartAt(kCoverX, 60), K::CoverPicture, 0));
	// On the picture at the height of a label row: the cover, not the label.
	CHECK(Is(panel.PartAt(kCoverX, 110), K::CoverPicture, 2));
	// Beside the picture, and below it in the block's last row.
	CHECK(Is(panel.PartAt(95, 60), K::CoverColumn, 0));
	CHECK(Is(panel.PartAt(kCoverX, 200), K::CoverColumn, 2));
	CHECK(Is(panel.PartAt(kCoverX, 46), K::CoverColumn, 0));
}

void ABlockWithoutAPictureIsCoverColumnOnly() {
	Panel panel;
	PartLayout at = panel.At(kCoverX, 60);
	at.coverPicture.reset();
	CHECK(Is(PartAt(at), K::CoverColumn, 0));
}

void TheInfoColumnCarriesTheLabelLevelBesideIt() {
	const Panel panel;
	const PanelPart beside = panel.PartAt(kInfoX, 50);
	CHECK(Is(beside, K::InfoColumn, 0));
	CHECK(beside.level == 0);
	CHECK(SectionLevelOf(beside) == std::optional<size_t>(0));
	const PanelPart track = panel.PartAt(kInfoX, 70);
	CHECK(Is(track, K::InfoColumn, 0));
	CHECK(!SectionLevelOf(track));
	CHECK(Is(panel.PartAt(kInfoX, 200), K::InfoColumn, 2));
}

void AHiddenInfoColumnIsTrackSpace() {
	Panel panel;
	PartLayout at = panel.At(kInfoX, 70);
	at.info = {};
	at.columns.erase(at.columns.begin() + 1);
	CHECK(Is(PartAt(at), K::RowSpace, 0));
}

void ThePinnedHeaderWinsOverEverythingItHides() {
	Panel panel;
	panel.pinned = PartLayout::Pinned{ 0, 60 };
	for (const int x : { kCoverX, kInfoX, kTitleX, kDurationX, kPastColumnsX }) {
		CHECK(Is(panel.PartAt(x, 50), K::PinnedHeader, 0));
		CHECK(Is(panel.PartAt(x, 0), K::PinnedHeader, 0));
	}
	// Below its bottom the rows show again.
	CHECK(Is(panel.PartAt(kTitleX, 60), K::LabelLine, 0));
	CHECK(Is(panel.PartAt(kCoverX, 60), K::CoverPicture, 0));
}

void ThePinnedHeaderStartsAtTheTopOfTheRows() {
	Panel panel;
	panel.pinned = PartLayout::Pinned{ 0, 60 };
	PartLayout at = panel.At(kTitleX, 50);
	at.top = 55;
	CHECK(PartAt(at).kind == K::LabelLine);
}

void EachLabelRowHasItsLevel() {
	Panel panel;
	panel.model.Rebuild({ "A", "A", "A" }, { "x", "x", "x" },
		{ { "Live", "Live", "Live" }, { "", "", "" }, { "Disc 1", "Disc 1", "Disc 2" } });
	// Track 0 has "Live" and "Disc 1" above it: two label rows from 44, track row from 84.
	panel.rowTops = { 44, 104, 124 };
	CHECK(panel.PartAt(kTitleX, 50).level == 0);
	CHECK(panel.PartAt(kTitleX, 70).level == 2);
	CHECK(Is(panel.PartAt(kTitleX, 90), K::TrackCell, 0));
	CHECK(panel.PartAt(kInfoX, 70).level == 2);
	// Track 2 shows only the level that changed.
	CHECK(panel.PartAt(kTitleX, 130).level == 2);
	CHECK(Is(panel.PartAt(kTitleX, 150), K::TrackCell, 2));
}

void TheRestOfARowIsRowSpace() {
	const Panel panel;
	// Below the last track row of the block, beside the taller cover.
	CHECK(Is(panel.PartAt(kTitleX, 180), K::RowSpace, 2));
	CHECK(Is(panel.PartAt(kDurationX, 144), K::RowSpace, 2));
	// Right of the last column.
	CHECK(Is(panel.PartAt(kPastColumnsX, 70), K::RowSpace, 0));
	CHECK(Is(panel.PartAt(kPastColumnsX, 50), K::RowSpace, 0));
}

void BelowTheRowsIsNothing() {
	const Panel panel;
	const PanelPart part = panel.PartAt(kTitleX, 230);
	CHECK(part.kind == K::Nothing);
	CHECK(part.item == SIZE_MAX);
	CHECK(panel.PartAt(kCoverX, 230).kind == K::Nothing);
}

void OnlyLabelRowsAndTheInfoColumnBesideThemTakeASection() {
	const Panel panel;
	CHECK(SectionLevelOf(panel.PartAt(kTitleX, 110)) == std::optional<size_t>(0));
	CHECK(!SectionLevelOf(panel.PartAt(kTitleX, 130)));
	CHECK(!SectionLevelOf(panel.PartAt(kCoverX, 110)));
	CHECK(!SectionLevelOf(panel.PartAt(kTitleX, 10)));
	CHECK(IsCoverColumn(panel.PartAt(kCoverX, 200)));
	CHECK(IsCoverColumn(panel.PartAt(kCoverX, 60)));
	CHECK(!IsCoverColumn(panel.PartAt(kInfoX, 60)));
}

// The rows of the panel above: track 2 shows from 104 to 144 and its row runs on to 220, empty beside the cover; the
// next group's header is 220-264 and its first track 264-284.
RowRange BoxRows(int top, int bottom, RowRange found) {
	const RowExtent rows[] = { { 44, 84 }, { 84, 104 }, { 104, 144 }, { 264, 284 } };
	return BandRows(top, bottom, found, rows[found.first], rows[found.first + found.count - 1]);
}

bool Rows(RowRange range, size_t first, size_t count) { return range.count == count && (count == 0 || range.first == first); }

void ASelectionBoxTakesOnlyTheTracksItTouches() {
	// Down from the empty space beside the cover: the list control finds track 2 at the top edge.
	CHECK(Rows(BoxRows(160, 200, { 2, 1 }), 0, 0));
	// On into the next group's header, which the list control counts to its first track.
	CHECK(Rows(BoxRows(160, 240, { 2, 2 }), 0, 0));
	// Up from the next group's first track into that space.
	CHECK(Rows(BoxRows(160, 270, { 2, 2 }), 3, 1));
	// Reaching up onto track 2 takes it; so does a box that ends on the top line of the next track.
	CHECK(Rows(BoxRows(143, 270, { 2, 2 }), 2, 2));
	CHECK(Rows(BoxRows(60, 264, { 0, 4 }), 0, 4));
	// Within the tracks nothing changes.
	CHECK(Rows(BoxRows(50, 130, { 0, 3 }), 0, 3));
	CHECK(Rows(BoxRows(90, 95, { 1, 1 }), 1, 1));
}

} // namespace

void RunPanelPartsTests() {
	AGroupHeaderIsItsGroupAcrossTheWholeWidth();
	ATrackCellIsTheTrackRowUnderItsLabels();
	ALabelRowOverTheDurationColumnIsNoTrackCell();
	TheCoverColumnTakesLabelRowsAndTheSpaceBelowTheTracks();
	ABlockWithoutAPictureIsCoverColumnOnly();
	TheInfoColumnCarriesTheLabelLevelBesideIt();
	AHiddenInfoColumnIsTrackSpace();
	ThePinnedHeaderWinsOverEverythingItHides();
	ThePinnedHeaderStartsAtTheTopOfTheRows();
	EachLabelRowHasItsLevel();
	TheRestOfARowIsRowSpace();
	BelowTheRowsIsNothing();
	OnlyLabelRowsAndTheInfoColumnBesideThemTakeASection();
	ASelectionBoxTakesOnlyTheTracksItTouches();
}
