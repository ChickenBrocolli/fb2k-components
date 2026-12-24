#include "check.h"

#include "controls/wheel_steps.h"

namespace {

using namespace wheel_steps;

// "One screen at a time" comes as WHEEL_PAGESCROLL, the largest unsigned number: it pages, and down stays down.
void OneScreenAtATimePagesTheRightWay() {
	CHECK(NotchPixels(3, 500) == 48);
	CHECK(NotchPixels(kPageScroll, 500) == 450);
	CHECK(NotchPixels(0, 500) == 0);
	WheelSteps steps;
	CHECK(steps.Take(-kWheelDelta, NotchPixels(kPageScroll, 500)) == -450);
	CHECK(steps.Take(kWheelDelta, NotchPixels(kPageScroll, 500)) == 450);
}

// A precision touchpad sends small parts of a notch; they add up instead of being lost.
void PartsOfANotchAddUp() {
	WheelSteps steps;
	const int notch = NotchPixels(3, 500);
	int moved = 0;
	for (int turn = 0; turn < 60; ++turn) moved += steps.Take(-2, notch);
	CHECK(moved == -48);
	// A turn the other way starts afresh rather than paying back what was kept.
	WheelSteps back;
	CHECK(back.Take(-2, notch) == 0);
	CHECK(back.Take(2, notch) == 0);
	CHECK(back.Take(kWheelDelta, notch) == 48);
	CHECK(back.Take(-kWheelDelta, notch) == -48);
}

} // namespace

void RunWheelStepsTests() {
	OneScreenAtATimePagesTheRightWay();
	PartsOfANotchAddUp();
}
