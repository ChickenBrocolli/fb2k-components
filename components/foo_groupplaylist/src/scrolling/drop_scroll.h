#pragma once

#include <algorithm>
#include <cmath>
#include <optional>

#include "scrolling/smooth_scroll_math.h"

// How the view scrolls while something is dragged near an edge of the panel, with smooth scrolling on: from where the
// pointer is, how far the view moves this frame. The window's part is PlaylistView::OnDropScrollTimer and
// StepDropScroll. Standard library only, so the unit tests build without Windows.
class DropScroll {
public:
	// The panel in client coordinates; right and bottom are outside it.
	struct Panel {
		int left = 0;
		int top = 0;
		int right = 0;
		int bottom = 0;
		// Where the rows show: the panel's top, or lower under a pinned header.
		int rowsTop = 0;
		int rowHeight = 0;
		int dpiX = 96;
		int dpiY = 96;
	};
	struct Point {
		int x = 0;
		int y = 0;
		bool operator==(const Point&) const = default;
	};

	bool Running() const { return m_run.has_value(); }

	// The list control's drop scroll timer ticked, so the drag goes on. The first tick starts from rest.
	void Tick(double nowMs) {
		if (!m_run) m_run = Run{ .frameMs = nowMs };
		m_run->tickMs = nowMs;
	}
	// The list control stops its timer when the drag leaves or ends.
	bool TicksStopped(double nowMs) const { return !m_run || nowMs - m_run->tickMs > 100; }
	void Stop() { m_run.reset(); }

	// The whole pixels the view moves in this frame. The edge zones are the list control's: two rows deep, at most a
	// quarter of the panel, at the top and bottom and, when the columns run past the panel, at the left and right.
	// With pinned headers the top zone starts under the pinned header, where the rows show. Without a pointer the view
	// stays and the time passes.
	Point Frame(double nowMs, const std::optional<Point>& pointer, const Panel& panel) {
		if (!m_run) return {};
		const double elapsed = (std::min)(nowMs - m_run->frameMs, 50.0);
		m_run->frameMs = nowMs;
		if (!pointer) return {};
		double target = 0;
		if (pointer->x >= panel.left && pointer->x < panel.right) {
			// Over the pinned header counts as the far end of the top zone.
			target = EdgeSpeed(pointer->y, panel.top, panel.rowsTop, panel.bottom, panel.rowHeight, panel.dpiY);
		}
		const int edge = target < 0 ? -1 : target > 0 ? 1 : 0;
		if (edge != m_run->edge) {
			m_run->edge = edge;
			m_run->edgeSinceMs = nowMs;
		}
		target *= smooth_scroll::DropScrollAcceleration(nowMs - m_run->edgeSinceMs);
		m_run->y.Advance(target, elapsed);

		double targetX = 0;
		if (pointer->y >= panel.top && pointer->y < panel.bottom) {
			targetX = EdgeSpeed(pointer->x, panel.left, panel.left, panel.right, panel.rowHeight, panel.dpiX);
		}
		m_run->x.Advance(targetX, elapsed);
		return { m_run->x.TakeWholePixels(), m_run->y.TakeWholePixels() };
	}

private:
	struct Axis {
		double speed = 0;
		// The part of a pixel not moved yet.
		double carry = 0;

		void Advance(double target, double elapsed) {
			speed = smooth_scroll::EaseDropScrollSpeed(speed, target, elapsed);
			if (target == 0 && std::abs(speed) < 0.01) speed = 0;
			carry += speed * elapsed;
		}
		int TakeWholePixels() {
			const int whole = static_cast<int>(carry);
			carry -= whole;
			return whole;
		}
	};
	struct Run {
		double tickMs = 0;
		double frameMs = 0;
		Axis x;
		Axis y;
		// Since when the pointer has stayed in one edge zone, -1 for the top and 1 for the bottom (DropScrollAcceleration).
		int edge = 0;
		double edgeSinceMs = 0;
	};

	// Towards the start (negative) or the end of one axis, zero between their zones. The zones lie within start to end,
	// and the first also takes what is before it, from outerStart.
	static double EdgeSpeed(int at, int outerStart, int start, int end, int rowHeight, int dpi) {
		const int zone = (std::min)(rowHeight * 2, (end - start) / 4);
		if (at >= outerStart && at < start + zone) return -smooth_scroll::DropScrollSpeedPxPerMs(start + zone - at, zone, dpi);
		if (at >= end - zone && at < end) return smooth_scroll::DropScrollSpeedPxPerMs(at - (end - zone), zone, dpi);
		return 0;
	}

	std::optional<Run> m_run;
};
