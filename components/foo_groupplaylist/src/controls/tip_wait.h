#pragma once

#include <optional>

// Whether a tooltip that waits (a field chip's) shows at once. The first one waits as long as Windows' tooltips do; once
// one has shown, the next shows at once while the pointer goes from one thing to the next: while one shows, or within
// that wait after it went away. Kept apart from the window so the unit tests build without Windows.
class TipWait {
public:
	void Shown() { m_showing = true; }

	void Gone(double nowMs) {
		if (m_showing) m_goneMs = nowMs;
		m_showing = false;
	}

	bool AtOnce(double nowMs, double waitMs) const { return m_showing || (m_goneMs && nowMs - *m_goneMs < waitMs); }

private:
	bool m_showing = false;
	std::optional<double> m_goneMs;
};
