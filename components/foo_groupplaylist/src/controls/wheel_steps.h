#pragma once

// How far the wheel scrolls a pane the component draws itself (CanvasPane), kept apart from the window so the unit
// tests build without Windows.

namespace wheel_steps {

constexpr int kWheelDelta = 120; // WHEEL_DELTA
constexpr unsigned kPageScroll = 0xFFFFFFFFu; // WHEEL_PAGESCROLL: the Windows setting "one screen at a time"
constexpr int kLinePixels = 16;

// The pixels one notch scrolls: the lines of the Windows setting, or nine tenths of the pane for "one screen at a time",
// as a press on the scroll bar beside its thumb pages.
inline int NotchPixels(unsigned lines, int paneHeight) {
	if (lines == kPageScroll) return paneHeight * 9 / 10;
	return static_cast<int>(lines > 1000 ? 1000 : lines) * kLinePixels;
}

// Wheel turns in pixels. A precision touchpad sends parts of a notch; what does not make a whole pixel is kept for the
// next turn the same way, rather than lost.
class WheelSteps {
public:
	// The pixels to scroll for this turn: positive scrolls up (towards the top), as the wheel's delta is.
	int Take(int delta, int notchPixels) {
		if ((delta > 0 && m_rest < 0) || (delta < 0 && m_rest > 0)) m_rest = 0;
		const long long total = m_rest + static_cast<long long>(delta) * notchPixels;
		const long long pixels = total / kWheelDelta;
		m_rest = total - pixels * kWheelDelta;
		return static_cast<int>(pixels);
	}

private:
	long long m_rest = 0;
};

} // namespace wheel_steps
