#include "check.h"

#include <vector>

#include "preset_editor/preview_picks.h"

namespace {

using Kind = PreviewPick::Kind;

void TextOpensItsLine() {
	CHECK((PickOfSpot(PreviewSpot::CoverText, 3, 6, false, 2) == PreviewPick{ Kind::Line, 3 }));
	CHECK((PickOfSpot(PreviewSpot::Header, 0, 6, false, 2) == PreviewPick{ Kind::Line, 0 }));
	CHECK((PickOfSpot(PreviewSpot::Label, 5, 6, true, 2) == PreviewPick{ Kind::Line, 5 }));
	// A right end opens its own line, in either view.
	CHECK((PickOfSpot(PreviewSpot::RightEnd, 1, 6, false, 2) == PreviewPick{ Kind::Line, 1 }));
	CHECK((PickOfSpot(PreviewSpot::RightEnd, 4, 6, true, 2) == PreviewPick{ Kind::Line, 4 }));
}

// A cover line that comes from no line of the editor picks nothing.
void ALineFromNoLinePicksNothing() {
	CHECK((PickOfSpot(PreviewSpot::CoverText, SIZE_MAX, 6, false, 2) == PreviewPick{}));
	CHECK((PickOfSpot(PreviewSpot::Label, 6, 6, false, 2) == PreviewPick{}));
}

void ACoverPicksTheImageRow() {
	CHECK((PickOfSpot(PreviewSpot::Cover, SIZE_MAX, 6, false, 2) == PreviewPick{ Kind::ImageRow, SIZE_MAX }));
}

// The Code view has no Image row to select: the cover's unit opens.
void ACoverInTheCodeViewOpensTheUnit() {
	CHECK((PickOfSpot(PreviewSpot::Cover, SIZE_MAX, 6, true, 2) == PreviewPick{ Kind::Line, 2 }));
	CHECK((PickOfSpot(PreviewSpot::Cover, SIZE_MAX, 6, true, SIZE_MAX) == PreviewPick{}));
}

void TheRowsThatDifferFlash() {
	CHECK((RowsThatFlash({ true, false, true, false }) == std::vector<size_t>{ 1, 3 }));
	CHECK((RowsThatFlash({ false }) == std::vector<size_t>{ 0 }));
}

// With every row the same, none flashes: the picture's outline does.
void NoRowFlashesWhenAllAreTheSame() {
	CHECK(RowsThatFlash({ true, true }).empty());
	CHECK(RowsThatFlash({}).empty());
}

} // namespace

void RunPreviewPicksTests() {
	TextOpensItsLine();
	ALineFromNoLinePicksNothing();
	ACoverPicksTheImageRow();
	ACoverInTheCodeViewOpensTheUnit();
	TheRowsThatDifferFlash();
	NoRowFlashesWhenAllAreTheSame();
}
