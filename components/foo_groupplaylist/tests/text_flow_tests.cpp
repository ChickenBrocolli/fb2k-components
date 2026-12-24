#include "check.h"

#include <cmath>

#include "common/text_flow.h"

namespace {

bool Near(double a, double b) {
	return std::abs(a - b) < 0.001;
}

// 0.1 pixel a millisecond: 200 pixels take two seconds.
const TextFlowTiming kTiming = { 0.1, 1000, 500, 800 };

void TheTextMovesAtASteadySpeed() {
	CHECK(TextFlowAt(0, 200, kTiming).offset == 0);
	CHECK(TextFlowAt(0, 200, kTiming).moving);
	CHECK(TextFlowAt(500, 200, kTiming).offset == 50);
	CHECK(TextFlowAt(1000, 200, kTiming).offset == 100);
	CHECK(TextFlowAt(1500, 200, kTiming).offset == 150);
}

// Where the text is follows the time alone, so frames drawn often or seldom show it in the same place.
void TheFramesDoNotChangeWhereItIs() {
	int previous = 0;
	for (double ms = 0; ms < 2000; ms += 16.7) {
		const int offset = TextFlowAt(ms, 200, kTiming).offset;
		CHECK(offset >= previous);
		previous = offset;
	}
}

void ItRestsAtTheEnd() {
	const TextFlowFrame atEnd = TextFlowAt(2000, 200, kTiming);
	CHECK(atEnd.offset == 200);
	CHECK(!atEnd.moving);
	CHECK(Near(atEnd.restLeftMs, 1000));
	CHECK(TextFlowAt(2900, 200, kTiming).offset == 200);
	CHECK(TextFlowAt(2900, 200, kTiming).restLeftMs > 99);
}

// From rest to rest: slow as it leaves the end, halfway at half the time, slow as it comes to the start.
void ItSlidesBackAndRestsAtTheStart() {
	const TextFlowFrame back = TextFlowAt(3250, 200, kTiming);
	CHECK(back.moving);
	CHECK(back.offset == 100);
	CHECK(TextFlowAt(3050, 200, kTiming).offset > 190);
	CHECK(TextFlowAt(3450, 200, kTiming).offset < 10);
	CHECK(TextFlowAt(3450, 200, kTiming).offset > 0);
	const TextFlowFrame atStart = TextFlowAt(3500, 200, kTiming);
	CHECK(atStart.offset == 0);
	CHECK(!atStart.moving);
	CHECK(Near(atStart.restLeftMs, 800));
}

// A round is 2000 + 1000 + 500 + 800 milliseconds.
void ItGoesRoundAgain() {
	CHECK(TextFlowAt(4310, 200, kTiming).offset == 1);
	CHECK(TextFlowAt(4310, 200, kTiming).moving);
	CHECK(TextFlowAt(4800, 200, kTiming).offset == 50);
	CHECK(TextFlowAt(4300 * 3 + 1000, 200, kTiming).offset == 100);
}

void TextThatFitsStaysStill() {
	CHECK(TextFlowAt(1000, 0, kTiming).offset == 0);
	CHECK(!TextFlowAt(1000, 0, kTiming).moving);
	CHECK(TextFlowAt(1000, -20, kTiming).offset == 0);
}

void TheSpeedFollowsTheDpi() {
	CHECK(Near(TextFlowTimingAt(192).pixelsPerMs, 2 * TextFlowTimingAt(96).pixelsPerMs));
	CHECK(TextFlowAt(1000, 500, TextFlowTimingAt(96)).offset == 50);
	CHECK(TextFlowAt(1000, 500, TextFlowTimingAt(144)).offset == 75);
	CHECK(Near(TextFlowTimingAt(96).backMs, 400));
}

} // namespace

void RunTextFlowTests() {
	TheTextMovesAtASteadySpeed();
	TheFramesDoNotChangeWhereItIs();
	ItRestsAtTheEnd();
	ItSlidesBackAndRestsAtTheStart();
	ItGoesRoundAgain();
	TextThatFitsStaysStill();
	TheSpeedFollowsTheDpi();
}
