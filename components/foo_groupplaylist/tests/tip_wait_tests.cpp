#include "check.h"

#include "controls/tip_wait.h"

namespace {

void TheFirstTipWaits() {
	const TipWait wait;
	CHECK(!wait.AtOnce(1000, 500));
}

// From one chip to the next: the next tip shows at once, across the gap between them too.
void AfterATipTheNextShowsAtOnce() {
	TipWait wait;
	wait.Shown();
	CHECK(wait.AtOnce(1000, 500));
	wait.Gone(1000);
	CHECK(wait.AtOnce(1000, 500));
	CHECK(wait.AtOnce(1499, 500));
}

void LongAfterTheLastTipTheNextWaitsAgain() {
	TipWait wait;
	wait.Shown();
	wait.Gone(1000);
	CHECK(!wait.AtOnce(1500, 500));
	CHECK(!wait.AtOnce(9000, 500));
}

// Hiding when nothing showed (the pointer only passed by) does not count as a tip that went away.
void HidingWithoutATipDoesNotCount() {
	TipWait wait;
	wait.Gone(1000);
	CHECK(!wait.AtOnce(1001, 500));
	wait.Shown();
	wait.Gone(2000);
	wait.Gone(2400);
	CHECK(!wait.AtOnce(2600, 500));
}

} // namespace

void RunTipWaitTests() {
	TheFirstTipWaits();
	AfterATipTheNextShowsAtOnce();
	LongAfterTheLastTipTheNextWaitsAgain();
	HidingWithoutATipDoesNotCount();
}
