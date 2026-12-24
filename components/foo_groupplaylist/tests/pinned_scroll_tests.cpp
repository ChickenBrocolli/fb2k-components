#include "check.h"

#include <vector>

#include "view/pinned_scroll.h"

namespace {

bool Has(const std::vector<ViewBox>& boxes, const ViewBox& box) {
	return std::find(boxes.begin(), boxes.end(), box) != boxes.end();
}

const ViewBox kView{ 0, 20, 300, 220 };

// A window of pixels. The rows show their own pattern, which moves with them; a still part shows its own, which
// moves with the part.
struct Scene {
	int rowsAt = 0;  // how far down the rows are on the window
	struct Part {
		ViewBox box;
		int content;
	};
	std::vector<Part> parts;

	int Pixel(int x, int y) const {
		// The last part wins, as the pinned header is drawn over the covers.
		for (auto part = parts.rbegin(); part != parts.rend(); ++part) {
			if (x >= part->box.left && x < part->box.right && y >= part->box.top && y < part->box.bottom) {
				return part->content * 100000 + (y - part->box.top) * 300 + (x - part->box.left);
			}
		}
		return 1 + (y - rowsAt) * 300 + x;
	}
};

using Window = std::vector<std::vector<int>>;

Window Draw(const Scene& scene) {
	Window window(kView.bottom, std::vector<int>(kView.right, 0));
	for (int y = kView.top; y < kView.bottom; ++y) {
		for (int x = kView.left; x < kView.right; ++x) window[y][x] = scene.Pixel(x, y);
	}
	return window;
}

// What the panel does with a plan: shifts the boxes (what is shifted out of a box is dropped, what it uncovers is
// garbage until drawn), then draws the new view in the drawn boxes.
Window Apply(Window window, const PinnedScrollPlan& plan, int shift, const Scene& after) {
	for (const ViewBox& box : plan.shifts) {
		const Window before = window;
		for (int y = box.top; y < box.bottom; ++y) {
			for (int x = box.left; x < box.right; ++x) {
				const int from = y - shift;
				window[y][x] = from >= box.top && from < box.bottom ? before[from][x] : -1;
			}
		}
	}
	for (const ViewBox& box : plan.draws) {
		for (int y = box.top; y < box.bottom; ++y) {
			for (int x = box.left; x < box.right; ++x) window[y][x] = after.Pixel(x, y);
		}
	}
	return window;
}

// The plan turns the window before the move into exactly the window after it.
bool PlanGivesTheNewView(const Scene& before, const Scene& after, const std::vector<StillPart>& parts, bool redrawStill = false) {
	const int shift = after.rowsAt - before.rowsAt;
	const PinnedScrollPlan plan = PlanPinnedScroll(kView, shift, parts, redrawStill);
	if (plan.drawAll) return true;
	return Apply(Draw(before), plan, shift, after) == Draw(after);
}

long long Area(const std::vector<ViewBox>& boxes) {
	long long area = 0;
	for (const ViewBox& box : boxes) area += static_cast<long long>(box.right - box.left) * (box.bottom - box.top);
	return area;
}

void WithoutStillPartsTheViewShiftsWhole() {
	const PinnedScrollPlan down = PlanPinnedScroll(kView, 7, {}, false);
	CHECK(!down.drawAll);
	CHECK(down.shifts.size() == 1 && Has(down.shifts, kView));
	CHECK(down.draws.size() == 1 && Has(down.draws, ViewBox{ 0, 20, 300, 27 }));
	const PinnedScrollPlan up = PlanPinnedScroll(kView, -7, {}, false);
	CHECK(up.draws.size() == 1 && Has(up.draws, ViewBox{ 0, 213, 300, 220 }));
	CHECK(PlanPinnedScroll(kView, 0, {}, false).shifts.empty());
}

// The pinned header of the same group in the same place is neither shifted nor drawn: only the uncovered rows are.
void AnUnchangedPinnedHeaderKeepsItsPixels() {
	const ViewBox header{ 0, 20, 300, 50 };
	const std::vector<StillPart> parts{ { header, header, true } };
	const PinnedScrollPlan up = PlanPinnedScroll(kView, -9, parts, false);
	CHECK(up.shifts.size() == 1 && Has(up.shifts, ViewBox{ 0, 50, 300, 220 }));
	CHECK(up.draws.size() == 1 && Has(up.draws, ViewBox{ 0, 211, 300, 220 }));
	const PinnedScrollPlan down = PlanPinnedScroll(kView, 9, parts, false);
	CHECK(down.draws.size() == 1 && Has(down.draws, ViewBox{ 0, 50, 300, 59 }));

	Scene before{ 0, { { header, 1 } } };
	Scene after{ -9, { { header, 1 } } };
	CHECK(PlanGivesTheNewView(before, after, parts));
	CHECK(PlanGivesTheNewView(after, before, parts));
}

// The next header pushes the pinned one up; nothing of it is shifted.
void APushedHeaderIsDrawnWhereItWasAndIs() {
	const ViewBox was{ 0, 20, 300, 50 };
	const ViewBox is{ 0, 20, 300, 44 };
	const std::vector<StillPart> parts{ { was, is, true } };
	const PinnedScrollPlan plan = PlanPinnedScroll(kView, -6, parts, false);
	CHECK(Has(plan.draws, was));
	CHECK(plan.shifts.size() == 1 && Has(plan.shifts, ViewBox{ 0, 50, 300, 220 }));
	CHECK(PlanGivesTheNewView(Scene{ 0, { { was, 1 } } }, Scene{ -6, { { ViewBox{ 0, 14, 300, 44 }, 1 } } }, parts));
}

// Another group's header pinned in the same place shows other pixels.
void AnotherHeaderInTheSamePlaceIsDrawn() {
	const ViewBox header{ 0, 20, 300, 50 };
	const std::vector<StillPart> parts{ { header, header, false } };
	CHECK(Has(PlanPinnedScroll(kView, -40, parts, false).draws, header));
	CHECK(PlanGivesTheNewView(Scene{ 0, { { header, 1 } } }, Scene{ -40, { { header, 2 } } }, parts));
}

// The header goes away (scrolled back to its group's own header) or comes.
void AHeaderThatComesOrGoesIsDrawn() {
	const ViewBox header{ 0, 20, 300, 50 };
	const std::vector<StillPart> goes{ { header, {}, false } };
	CHECK(Has(PlanPinnedScroll(kView, 12, goes, false).draws, header));
	CHECK(PlanGivesTheNewView(Scene{ 0, { { header, 1 } } }, Scene{ 12, {} }, goes));
	const std::vector<StillPart> comes{ { {}, header, false } };
	CHECK(PlanGivesTheNewView(Scene{ 0, {} }, Scene{ -12, { { header, 1 } } }, comes));
}

// A cover kept below the pinned header in a column in the middle: that column shifts only below the cover, and the
// cover keeps its pixels.
void AStillCoverKeepsItsPixelsInItsColumn() {
	const ViewBox header{ 0, 20, 300, 50 };
	const ViewBox cover{ 100, 50, 180, 130 };
	const std::vector<StillPart> parts{ { header, header, true }, { cover, cover, true } };
	const PinnedScrollPlan plan = PlanPinnedScroll(kView, -5, parts, false);
	CHECK(plan.shifts.size() == 3);
	CHECK(Has(plan.shifts, ViewBox{ 0, 50, 100, 220 }));
	CHECK(Has(plan.shifts, ViewBox{ 100, 130, 180, 220 }));
	CHECK(Has(plan.shifts, ViewBox{ 180, 50, 300, 220 }));
	// The uncovered rows at the bottom, as one.
	CHECK(plan.draws.size() == 1 && Has(plan.draws, ViewBox{ 0, 215, 300, 220 }));
	const Scene before{ 0, { { cover, 2 }, { header, 1 } } };
	const Scene after{ -5, { { cover, 2 }, { header, 1 } } };
	CHECK(PlanGivesTheNewView(before, after, parts));
	CHECK(PlanGivesTheNewView(after, before, parts));
}

// The end of its block pushes the cover up.
void APushedCoverIsDrawnWhereItWasAndIs() {
	const ViewBox header{ 0, 20, 300, 50 };
	const ViewBox was{ 100, 50, 180, 130 };
	const ViewBox is{ 100, 42, 180, 122 };
	const std::vector<StillPart> parts{ { header, header, true }, { was, is, true } };
	const PinnedScrollPlan plan = PlanPinnedScroll(kView, -8, parts, false);
	CHECK(Has(plan.draws, was) && Has(plan.draws, is));
	CHECK(PlanGivesTheNewView(Scene{ 0, { { was, 2 }, { header, 1 } } }, Scene{ -8, { { is, 2 }, { header, 1 } } }, parts));
}

// A drop line or a selection band is drawn over the still parts and moves with the rows: they are drawn each time.
void SomethingOverTheStillPartsDrawsThemAgain() {
	const ViewBox header{ 0, 20, 300, 50 };
	const std::vector<StillPart> parts{ { header, header, true } };
	CHECK(!Has(PlanPinnedScroll(kView, -4, parts, false).draws, header));
	CHECK(Has(PlanPinnedScroll(kView, -4, parts, true).draws, header));
}

// A move of a whole view or more leaves nothing to shift.
void AWholeViewMoveDrawsEverything() {
	CHECK(PlanPinnedScroll(kView, 200, {}, false).drawAll);
	CHECK(PlanPinnedScroll(kView, -250, {}, false).drawAll);
	CHECK(!PlanPinnedScroll(kView, 199, {}, false).drawAll);
}

// A free run shorter than the move keeps nothing: it is drawn whole, not shifted.
void AShortRunIsDrawnWhole() {
	const ViewBox header{ 0, 20, 300, 50 };
	const ViewBox cover{ 100, 50, 180, 200 };
	const std::vector<StillPart> parts{ { header, header, true }, { cover, cover, true } };
	const PinnedScrollPlan plan = PlanPinnedScroll(kView, -30, parts, false);
	CHECK(!Has(plan.shifts, ViewBox{ 100, 200, 180, 220 }));
	CHECK(Has(plan.draws, ViewBox{ 100, 200, 180, 220 }));
	CHECK(PlanGivesTheNewView(Scene{ 0, { { cover, 2 }, { header, 1 } } }, Scene{ -30, { { cover, 2 }, { header, 1 } } }, parts));
}

// Two still columns side by side (cover and info) and parts reaching out of the view.
void ColumnsSideBySideAndPartsOutOfView() {
	const ViewBox header{ 0, -10, 300, 40 };
	const ViewBox cover{ 0, 40, 80, 120 };
	const ViewBox info{ 80, 40, 160, 120 };
	const std::vector<StillPart> parts{ { header, header, true }, { cover, cover, true }, { info, info, true } };
	const PinnedScrollPlan plan = PlanPinnedScroll(kView, 11, parts, false);
	CHECK(Has(plan.shifts, ViewBox{ 0, 120, 160, 220 }));
	CHECK(Has(plan.shifts, ViewBox{ 160, 40, 300, 220 }));
	CHECK(PlanGivesTheNewView(Scene{ 0, { { cover, 2 }, { info, 3 }, { header, 1 } } }, Scene{ 11, { { cover, 2 }, { info, 3 }, { header, 1 } } }, parts));
}

// The same with the info column on the left: its strip comes after the cover's in the list of strips to draw and joins
// it from there.
void TheInfoColumnOnTheLeft() {
	const ViewBox info{ 0, 40, 80, 120 };
	const ViewBox infoIs{ 0, 40, 80, 110 };
	const ViewBox cover{ 80, 40, 160, 120 };
	const ViewBox coverIs{ 80, 40, 160, 110 };
	const std::vector<StillPart> parts{ { cover, coverIs, true }, { info, infoIs, true } };
	const PinnedScrollPlan plan = PlanPinnedScroll(kView, -10, parts, false);
	CHECK(Has(plan.draws, ViewBox{ 0, 40, 160, 120 }));
	CHECK(!Has(plan.draws, cover) && !Has(plan.draws, info));
	CHECK(PlanGivesTheNewView(Scene{ 0, { { cover, 2 }, { info, 3 } } }, Scene{ -10, { { ViewBox{ 80, 30, 160, 110 }, 2 }, { ViewBox{ 0, 30, 80, 110 }, 3 } } }, parts));
}

// Every move from -60 to 60 across a push of the header and of a cover, and the drawn area stays small: the rows
// uncovered and the still parts that changed, never the whole view.
void EveryMoveGivesTheNewView() {
	for (int shift = -60; shift <= 60; ++shift) {
		if (shift == 0) continue;
		const ViewBox headerWas{ 0, 20, 300, 50 };
		const ViewBox headerIs = shift < 0 ? ViewBox{ 0, 20, 300, (std::max)(21, 50 + shift / 2) } : headerWas;
		const ViewBox coverWas{ 200, 50, 260, 110 };
		const ViewBox coverIs = shift < -30 ? ViewBox{ 200, 50 + shift + 30, 260, 110 + shift + 30 } : coverWas;
		const std::vector<StillPart> parts{ { headerWas, headerIs, true }, { coverWas, coverIs, true } };
		const Scene before{ 0, { { coverWas, 2 }, { headerWas, 1 } } };
		const Scene after{ shift, { { coverIs, 2 }, { headerIs, 1 } } };
		CHECK(PlanGivesTheNewView(before, after, parts));
		CHECK(PlanGivesTheNewView(before, after, parts, true));
		const PinnedScrollPlan plan = PlanPinnedScroll(kView, shift, parts, false);
		long long changed = 0;
		for (const StillPart& part : parts) {
			if (!part.Unchanged()) changed += Area({ part.before, part.after });
		}
		CHECK(Area(plan.draws) <= 300LL * std::abs(shift) + changed);
	}
}

} // namespace

void RunPinnedScrollTests() {
	WithoutStillPartsTheViewShiftsWhole();
	AnUnchangedPinnedHeaderKeepsItsPixels();
	APushedHeaderIsDrawnWhereItWasAndIs();
	AnotherHeaderInTheSamePlaceIsDrawn();
	AHeaderThatComesOrGoesIsDrawn();
	AStillCoverKeepsItsPixelsInItsColumn();
	APushedCoverIsDrawnWhereItWasAndIs();
	SomethingOverTheStillPartsDrawsThemAgain();
	AWholeViewMoveDrawsEverything();
	AShortRunIsDrawnWhole();
	ColumnsSideBySideAndPartsOutOfView();
	TheInfoColumnOnTheLeft();
	EveryMoveGivesTheNewView();
}
