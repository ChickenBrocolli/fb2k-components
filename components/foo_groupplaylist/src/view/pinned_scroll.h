#pragma once

#include <algorithm>
#include <cstdlib>
#include <utility>
#include <vector>

// How the view scrolls while pinned headers are on: which parts of the window are shifted with the rows, which are
// drawn anew, and which are left as they are.
//
// The list control scrolls by shifting the window's pixels and drawing what that uncovers. With pinned headers some
// parts of the window do not move with the rows: the pinned header across the top, and below it a cover with its text
// that stays in view while its block's tracks scroll by. Shifted with the rows they would show in the wrong place until
// drawn again, a frame or more later, and seem to shake. So the window is shifted piece by piece around them. A part
// that stays where it was, showing the same thing, keeps its pixels and is not drawn at all; a part that changed (the
// next header pushing the pinned one out, a cover pushed up by the end of its block) is drawn anew where it was and
// where it is now. Standard library only, so the unit tests build without the foobar2000 SDK.

// A rectangle in window coordinates; right and bottom are outside it.
struct ViewBox {
	int left = 0;
	int top = 0;
	int right = 0;
	int bottom = 0;
	bool Empty() const { return right <= left || bottom <= top; }
	bool operator==(const ViewBox&) const = default;
};

inline ViewBox Intersect(const ViewBox& a, const ViewBox& b) {
	ViewBox box{ (std::max)(a.left, b.left), (std::max)(a.top, b.top), (std::min)(a.right, b.right), (std::min)(a.bottom, b.bottom) };
	return box.Empty() ? ViewBox{} : box;
}

inline bool Contains(const ViewBox& outer, const ViewBox& inner) {
	return !inner.Empty() && inner.left >= outer.left && inner.top >= outer.top && inner.right <= outer.right && inner.bottom <= outer.bottom;
}

// A part that does not move with the rows, where it was before the move and where it is after it. An empty box: it was
// not there, or is not there now.
struct StillPart {
	ViewBox before;
	ViewBox after;
	// The same header or the same block's cover. In the same place it then still shows the same pixels.
	bool sameContent = false;
	bool Unchanged() const { return sameContent && before == after; }
};

struct PinnedScrollPlan {
	// The move is a whole view or more: everything is drawn anew, nothing is shifted.
	bool drawAll = false;
	// Shifted by the rows' move, each within itself. Pixels shifted out of a box are dropped.
	std::vector<ViewBox> shifts;
	// Drawn anew: the still parts that changed, and what the shifts uncover.
	std::vector<ViewBox> draws;
};

namespace pinned_scroll_detail {

// The parts of [top, bottom) that none of the boxes cover, top to bottom.
inline std::vector<std::pair<int, int>> FreeRuns(int top, int bottom, std::vector<std::pair<int, int>> taken) {
	std::sort(taken.begin(), taken.end());
	std::vector<std::pair<int, int>> runs;
	int y = top;
	for (const auto& [from, to] : taken) {
		if (from > y) runs.push_back({ y, (std::min)(from, bottom) });
		y = (std::max)(y, to);
		if (y >= bottom) break;
	}
	if (y < bottom) runs.push_back({ y, bottom });
	return runs;
}

} // namespace pinned_scroll_detail

// view: the part of the window the rows show in. shift: how far the rows move down on the window (up is negative).
// redrawStill: something drawn over the still parts moves with the rows (a drop line, a selection band), so they are
// drawn anew even where they stayed the same.
inline PinnedScrollPlan PlanPinnedScroll(const ViewBox& view, int shift, const std::vector<StillPart>& parts, bool redrawStill) {
	using namespace pinned_scroll_detail;
	PinnedScrollPlan plan;
	if (view.Empty() || shift == 0) return plan;
	if (std::abs(shift) >= view.bottom - view.top) {
		plan.drawAll = true;
		return plan;
	}

	// Kept out of the shift: every place a still part was or is.
	std::vector<ViewBox> kept;
	for (const StillPart& part : parts) {
		const bool draw = redrawStill || !part.Unchanged();
		for (const ViewBox& box : { part.before, part.after }) {
			const ViewBox inView = Intersect(box, view);
			if (inView.Empty()) continue;
			kept.push_back(inView);
			if (draw && std::find(plan.draws.begin(), plan.draws.end(), inView) == plan.draws.end()) plan.draws.push_back(inView);
		}
	}

	// The rest is cut into columns where the kept boxes begin and end. Within a column the same rows are free from top
	// to bottom, so each free run of a column is a rectangle that shifts within itself.
	std::vector<int> edges{ view.left, view.right };
	for (const ViewBox& box : kept) {
		edges.push_back(box.left);
		edges.push_back(box.right);
	}
	std::sort(edges.begin(), edges.end());
	edges.erase(std::unique(edges.begin(), edges.end()), edges.end());

	struct Column {
		int left, right;
		std::vector<std::pair<int, int>> runs;
	};
	std::vector<Column> columns;
	for (size_t i = 0; i + 1 < edges.size(); ++i) {
		const int left = edges[i], right = edges[i + 1];
		std::vector<std::pair<int, int>> taken;
		for (const ViewBox& box : kept) {
			if (box.left <= left && box.right >= right) taken.push_back({ box.top, box.bottom });
		}
		std::vector<std::pair<int, int>> runs = FreeRuns(view.top, view.bottom, std::move(taken));
		// Neighbouring columns with the same free runs shift as one.
		if (!columns.empty() && columns.back().right == left && columns.back().runs == runs) columns.back().right = right;
		else columns.push_back({ left, right, std::move(runs) });
	}

	for (const Column& column : columns) {
		for (const auto& [top, bottom] : column.runs) {
			const ViewBox run{ column.left, top, column.right, bottom };
			if (std::abs(shift) >= bottom - top) {
				// Nothing of it stays in it: drawn whole.
				plan.draws.push_back(run);
				continue;
			}
			plan.shifts.push_back(run);
			plan.draws.push_back(shift > 0 ? ViewBox{ run.left, run.top, run.right, run.top + shift } : ViewBox{ run.left, run.bottom + shift, run.right, run.bottom });
		}
	}

	// Side by side at the same height they are drawn as one.
	for (bool joined = true; joined;) {
		joined = false;
		for (auto a = plan.draws.begin(); a != plan.draws.end(); ++a) {
			const auto b = std::find_if(plan.draws.begin(), plan.draws.end(), [&](const ViewBox& box) {
				return box.top == a->top && box.bottom == a->bottom && box.left == a->right;
			});
			if (b == plan.draws.end()) continue;
			a->right = b->right;
			plan.draws.erase(b);
			joined = true;
			// The erase may have moved the box a stands on.
			break;
		}
	}
	return plan;
}
