#include <cstdlib>

#include "check.h"

#include "scrolling/drop_scroll.h"

namespace {

using Point = DropScroll::Point;
using Panel = DropScroll::Panel;

// 400 by 400 with rows of 20, so each zone is 40 deep.
constexpr Panel kPanel{ .right = 400, .bottom = 400, .rowHeight = 20 };
constexpr Point kMiddle{ 200, 200 };

// How far the view moves in frames 16 ms apart while the timer ticks and the pointer rests at a point.
Point Scrolled(DropScroll& scroll, const std::optional<Point>& pointer, const Panel& panel, double fromMs, int frames) {
	Point moved;
	for (int frame = 1; frame <= frames; ++frame) {
		const double now = fromMs + frame * 16.0;
		scroll.Tick(now);
		const Point step = scroll.Frame(now, pointer, panel);
		moved.x += step.x;
		moved.y += step.y;
	}
	return moved;
}

Point ScrolledFromRest(const Point& pointer, const Panel& panel = kPanel, int frames = 30) {
	DropScroll scroll;
	scroll.Tick(0);
	return Scrolled(scroll, pointer, panel, 0, frames);
}

void EachEdgeScrollsItsOwnWay() {
	CHECK(ScrolledFromRest(kMiddle) == Point{});
	CHECK(ScrolledFromRest({ 200, 5 }).y < 0 && ScrolledFromRest({ 200, 5 }).x == 0);
	CHECK(ScrolledFromRest({ 200, 395 }).y > 0 && ScrolledFromRest({ 200, 395 }).x == 0);
	CHECK(ScrolledFromRest({ 5, 200 }).x < 0 && ScrolledFromRest({ 5, 200 }).y == 0);
	CHECK(ScrolledFromRest({ 395, 200 }).x > 0 && ScrolledFromRest({ 395, 200 }).y == 0);
	const Point corner = ScrolledFromRest({ 395, 395 });
	CHECK(corner.x > 0 && corner.y > 0);
	// Nearer the edge is faster.
	CHECK(ScrolledFromRest({ 200, 398 }).y > ScrolledFromRest({ 200, 375 }).y);
}

void TheZonesAreTwoRowsDeepAtMostAQuarter() {
	CHECK(ScrolledFromRest({ 200, 39 }, kPanel, 200).y < 0);
	CHECK(ScrolledFromRest({ 200, 40 }, kPanel, 200).y == 0);
	CHECK(ScrolledFromRest({ 200, 360 }, kPanel, 200).y == 0);
	CHECK(ScrolledFromRest({ 200, 361 }, kPanel, 200).y > 0);
	Panel tallRows = kPanel;
	tallRows.rowHeight = 100;
	CHECK(ScrolledFromRest({ 200, 99 }, tallRows, 200).y < 0);
	CHECK(ScrolledFromRest({ 200, 100 }, tallRows, 200).y == 0);
}

void OutsideThePanelNothingScrolls() {
	for (const Point& outside : { Point{ 200, -1 }, Point{ 200, 400 }, Point{ -1, 200 }, Point{ 400, 200 }, Point{ -1, 5 }, Point{ 400, 395 } }) {
		CHECK(ScrolledFromRest(outside) == Point{});
	}
}

// The top zone starts where the rows show, and the pinned header above it scrolls as fast as its far end.
void APinnedHeaderMovesTheTopZoneDown() {
	Panel pinned = kPanel;
	pinned.rowsTop = 60;
	CHECK(ScrolledFromRest({ 200, 70 }).y == 0);
	CHECK(ScrolledFromRest({ 200, 70 }, pinned).y < 0);
	CHECK(ScrolledFromRest({ 200, 100 }, pinned).y == 0);
	CHECK(ScrolledFromRest({ 200, 0 }, pinned) == ScrolledFromRest({ 200, 60 }, pinned));
}

void HoldingAtTheTopOrBottomSpeedsUpButNotAtTheSides() {
	DropScroll scroll;
	scroll.Tick(0);
	const Point corner{ 395, 395 };
	Scrolled(scroll, corner, kPanel, 0, 30);
	const Point early = Scrolled(scroll, corner, kPanel, 480, 10);
	Scrolled(scroll, corner, kPanel, 640, 160);
	const Point late = Scrolled(scroll, corner, kPanel, 3200, 10);
	CHECK(late.y > 2 * early.y);
	CHECK(std::abs(late.x - early.x) <= 1);
}

void LeavingTheZoneComesToRest() {
	DropScroll scroll;
	scroll.Tick(0);
	Scrolled(scroll, Point{ 200, 395 }, kPanel, 0, 30);
	CHECK(Scrolled(scroll, kMiddle, kPanel, 480, 10).y > 0);
	Scrolled(scroll, kMiddle, kPanel, 640, 60);
	CHECK(Scrolled(scroll, kMiddle, kPanel, 1600, 60) == Point{});
	CHECK(scroll.Running());
}

// Slower than a pixel a frame still moves, a pixel now and then.
void PartsOfAPixelAddUp() {
	DropScroll scroll;
	scroll.Tick(0);
	const Point slow{ 200, 361 };
	int moves = 0;
	for (int frame = 1; frame <= 60; ++frame) {
		const Point step = Scrolled(scroll, slow, kPanel, (frame - 1) * 16.0, 1);
		CHECK(step.y == 0 || step.y == 1);
		moves += step.y;
	}
	CHECK(moves > 0 && moves < 60);
}

// A late frame moves the view as 50 ms would, not all at once.
void ALateFrameDoesNotJump() {
	const auto lateFrame = [](double gapMs) {
		DropScroll scroll;
		scroll.Tick(0);
		Scrolled(scroll, Point{ 200, 399 }, kPanel, 0, 20);
		return scroll.Frame(320 + gapMs, Point{ 200, 399 }, kPanel);
	};
	CHECK(lateFrame(50).y > lateFrame(16).y);
	CHECK(lateFrame(90) == lateFrame(50));
}

void WithoutAPointerTheViewStaysAndTheTimePasses() {
	DropScroll scroll;
	scroll.Tick(0);
	CHECK(Scrolled(scroll, std::nullopt, kPanel, 0, 30) == Point{});
	DropScroll fresh;
	fresh.Tick(480);
	CHECK(Scrolled(scroll, Point{ 200, 395 }, kPanel, 480, 20) == Scrolled(fresh, Point{ 200, 395 }, kPanel, 480, 20));
}

void ItRunsWhileTheTimerTicksAndStartsAgainFromRest() {
	DropScroll scroll;
	CHECK(!scroll.Running() && scroll.TicksStopped(0));
	CHECK(scroll.Frame(16, Point{ 200, 395 }, kPanel) == Point{});
	scroll.Tick(1000);
	CHECK(scroll.Running());
	CHECK(!scroll.TicksStopped(1100));
	CHECK(scroll.TicksStopped(1101));
	const Point first = Scrolled(scroll, Point{ 200, 395 }, kPanel, 1000, 20);
	scroll.Stop();
	CHECK(!scroll.Running());
	scroll.Tick(5000);
	CHECK(Scrolled(scroll, Point{ 200, 395 }, kPanel, 5000, 20) == first);
}

} // namespace

void RunDropScrollTests() {
	EachEdgeScrollsItsOwnWay();
	TheZonesAreTwoRowsDeepAtMostAQuarter();
	OutsideThePanelNothingScrolls();
	APinnedHeaderMovesTheTopZoneDown();
	HoldingAtTheTopOrBottomSpeedsUpButNotAtTheSides();
	LeavingTheZoneComesToRest();
	PartsOfAPixelAddUp();
	ALateFrameDoesNotJump();
	WithoutAPointerTheViewStaysAndTheTimePasses();
	ItRunsWhileTheTimerTicksAndStartsAgainFromRest();
}
