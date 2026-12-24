#include "check.h"

#include "preset_editor/drag_open.h"

namespace {

constexpr double kWait = DragOpen::kWaitMs;
const OpenSpot kFirstOpen{ 0, 1, false };

void ALineOpensAfterTheWait() {
	DragOpen drag;
	CHECK(!drag.Left(1000));
	CHECK(drag.Over(3, 1000));
	CHECK(drag.Left(1000) == kWait);
	CHECK(!drag.Take(1000 + kWait - 1, kFirstOpen));
	CHECK(drag.Left(1000 + kWait - 1) == 1.0);
	CHECK(drag.Take(1000 + kWait, kFirstOpen) == size_t{ 3 });
	// Once.
	CHECK(!drag.Take(1000 + 2 * kWait, kFirstOpen));
	CHECK(!drag.Left(1000 + 2 * kWait));
}

void MovingOnTheLineKeepsTheWait() {
	DragOpen drag;
	drag.Over(3, 1000);
	CHECK(!drag.Over(3, 1300));
	CHECK(!drag.Over(3, 1600));
	CHECK(drag.Take(1000 + kWait, kFirstOpen) == size_t{ 3 });
}

void LeavingTheLineStartsTheWaitAgain() {
	DragOpen drag;
	drag.Over(3, 1000);
	CHECK(drag.Over(std::nullopt, 1500));
	CHECK(!drag.Left(1500));
	CHECK(!drag.Take(1000 + kWait, kFirstOpen));
	CHECK(drag.Over(3, 1600));
	CHECK(!drag.Take(1000 + kWait, kFirstOpen));
	CHECK(drag.Take(1600 + kWait, kFirstOpen) == size_t{ 3 });
}

void AnotherLineWaitsOnItsOwn() {
	DragOpen drag;
	drag.Over(3, 1000);
	CHECK(drag.Over(4, 1600));
	CHECK(!drag.Take(1000 + kWait, kFirstOpen));
	CHECK(drag.Take(1600 + kWait, kFirstOpen) == size_t{ 4 });
}

// An open line, and any place that takes no chip, is nothing to wait for.
void OffTheClosedLinesNothingOpens() {
	DragOpen drag;
	CHECK(!drag.Over(std::nullopt, 1000));
	CHECK(!drag.Take(1000 + 10 * kWait, kFirstOpen));
	CHECK(!drag.End());
}

// Several lines opened one after another: what was open before the first comes back.
void ADragWithoutADropGivesBackWhatWasOpen() {
	DragOpen drag;
	drag.Over(3, 1000);
	drag.Take(1000 + kWait, kFirstOpen);
	drag.Opened(std::nullopt);
	drag.Over(4, 3000);
	CHECK(drag.Take(3000 + kWait, OpenSpot{ 3 }) == size_t{ 4 });
	drag.Opened(std::nullopt);
	CHECK(drag.End() == kFirstOpen);
	// The next drag starts afresh.
	CHECK(!drag.End());
	drag.Over(5, 9000);
	drag.Take(9000 + kWait, OpenSpot{ SIZE_MAX, std::nullopt, true });
	CHECK((drag.End() == OpenSpot{ SIZE_MAX, std::nullopt, true }));
}

void ADragThatOpenedNothingGivesBackNothing() {
	DragOpen drag;
	drag.Over(3, 1000);
	CHECK(!drag.End());
	CHECK(!drag.Left(1500));
	CHECK(!drag.Take(1000 + kWait, kFirstOpen));
}

// The line opened, the one above it closed, and the rows moved: the row now under the resting pointer stays closed.
void ALineThatSlidUnderThePointerStaysClosed() {
	DragOpen drag;
	drag.Over(3, 1000);
	drag.Take(1000 + kWait, kFirstOpen);
	// The layout with the line open aims at the row under the pointer before Opened is told.
	drag.Over(4, 1000 + kWait);
	drag.Opened(4);
	CHECK(!drag.Over(4, 3000));
	CHECK(!drag.Take(9000, OpenSpot{ 3 }));
	// The rows went by under the pointer, and it is over the row again.
	drag.Over(std::nullopt, 9000);
	CHECK(drag.Over(4, 9100));
	CHECK(drag.Take(9100 + kWait, OpenSpot{ 3 }) == size_t{ 4 });
}

void ALineThatSlidUnderThePointerWaitsOnceThePointerMoves() {
	DragOpen drag;
	drag.Over(3, 1000);
	drag.Take(1000 + kWait, kFirstOpen);
	drag.Opened(4);
	drag.PointerMoved();
	CHECK(drag.Over(4, 3000));
	// Moving on does not start the wait again.
	drag.PointerMoved();
	CHECK(!drag.Over(4, 3300));
	CHECK(!drag.Take(3000 + kWait - 1, OpenSpot{ 3 }));
	CHECK(drag.Take(3000 + kWait, OpenSpot{ 3 }) == size_t{ 4 });
}

void FromALineThatSlidUnderThePointerTheNextWaits() {
	DragOpen drag;
	drag.Over(3, 1000);
	drag.Take(1000 + kWait, kFirstOpen);
	drag.Opened(4);
	CHECK(drag.Over(5, 3000));
	CHECK(drag.Take(3000 + kWait, OpenSpot{ 3 }) == size_t{ 5 });
}

} // namespace

void RunDragOpenTests() {
	ALineOpensAfterTheWait();
	MovingOnTheLineKeepsTheWait();
	LeavingTheLineStartsTheWaitAgain();
	AnotherLineWaitsOnItsOwn();
	OffTheClosedLinesNothingOpens();
	ADragWithoutADropGivesBackWhatWasOpen();
	ADragThatOpenedNothingGivesBackNothing();
	ALineThatSlidUnderThePointerStaysClosed();
	ALineThatSlidUnderThePointerWaitsOnceThePointerMoves();
	FromALineThatSlidUnderThePointerTheNextWaits();
}
