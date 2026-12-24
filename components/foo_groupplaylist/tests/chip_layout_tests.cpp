#include "check.h"

#include <vector>

#include "preset_editor/chip_layout.h"

namespace {

bool Same(const ChipRect& a, const ChipRect& b) {
	return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

// A box from 10 to 110, chips 20 tall and 4 apart.
std::vector<ChipRect> Wrapped(const std::vector<int>& widths, bool toEnd = false) {
	return WrapChips(widths, 10, 110, 8, 20, 4, toEnd);
}

void ChipsStandSideBySideUntilTheRowIsFull() {
	const std::vector<ChipRect> places = Wrapped({ 40, 56, 30 });
	CHECK(places.size() == 3);
	CHECK(Same(places[0], { 10, 8, 50, 28 }));
	// Up to the very edge.
	CHECK(Same(places[1], { 54, 8, 110, 28 }));
	CHECK(Same(places[2], { 10, 32, 40, 52 }));
	CHECK(Wrapped({}).empty());
}

void AChipWiderThanTheRowIsCutToIt() {
	const std::vector<ChipRect> places = Wrapped({ 30, 400, 30 });
	CHECK(Same(places[1], { 10, 32, 110, 52 }));
	CHECK(Same(places[2], { 10, 56, 40, 76 }));
}

void EachRowOfARightEndEndsAtTheRight() {
	const std::vector<ChipRect> places = Wrapped({ 40, 40, 30 }, true);
	CHECK(Same(places[0], { 26, 8, 66, 28 }));
	CHECK(Same(places[1], { 70, 8, 110, 28 }));
	CHECK(Same(places[2], { 80, 32, 110, 52 }));
}

void ButtonsAreLeftOutFromTheEnd() {
	CHECK(ButtonsThatFit({ 40, 40, 40 }, 0, 5, 130) == 3);
	CHECK(ButtonsThatFit({ 40, 40, 40 }, 0, 5, 129) == 2);
	CHECK(ButtonsThatFit({ 40, 40, 40 }, 0, 5, 39) == 0);
	CHECK(ButtonsThatFit({}, 0, 5, 100) == 0);
}

// "More fields..." and "Type text" stay however narrow the row is.
void TheLastButtonKeepsItsRoom() {
	CHECK(ButtonsThatFit({ 40, 40 }, 30, 5, 120) == 2);
	CHECK(ButtonsThatFit({ 40, 40 }, 30, 5, 119) == 1);
	CHECK(ButtonsThatFit({ 40, 40 }, 30, 5, 20) == 0);
}

} // namespace

void RunChipLayoutTests() {
	ChipsStandSideBySideUntilTheRowIsFull();
	AChipWiderThanTheRowIsCutToIt();
	EachRowOfARightEndEndsAtTheRight();
	ButtonsAreLeftOutFromTheEnd();
	TheLastButtonKeepsItsRoom();
}
