#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

// A closed line opens by itself while a dragged chip rests on it, as a folder does in Windows Explorer, so the chip can be
// dropped between the chips of its box. ChipEditor says what the pointer is on, keeps the timer and has the lines opened.
// Standard library only, so the unit tests build without the foobar2000 SDK.

// What is open in the list of lines: a line, SIZE_MAX for none, with its selected chip; or the Cover part's Image row.
struct OpenSpot {
	size_t line = SIZE_MAX;
	std::optional<size_t> chip;
	bool imageRow = false;

	bool operator==(const OpenSpot&) const = default;
};

class DragOpen {
public:
	// How long the chip rests on a closed line before it opens.
	static constexpr double kWaitMs = 600;

	// The chip is over this closed line now, one that takes it; nothing anywhere else. True when the wait began or ended.
	bool Over(std::optional<size_t> line, double nowMs) {
		if (line != m_slidUnder) m_slidUnder.reset();
		const std::optional<size_t> waiting = m_slidUnder ? std::nullopt : line;
		if (waiting == m_waiting) return false;
		m_waiting = waiting;
		m_sinceMs = nowMs;
		return true;
	}

	// How long until the line under the chip opens; nothing while none waits.
	std::optional<double> Left(double nowMs) const {
		if (!m_waiting) return std::nullopt;
		return (std::max)(0.0, m_sinceMs + kWaitMs - nowMs);
	}

	// The line to open now, if one has waited long enough. open: what is open until then, which the drag's first line to
	// open puts away for End.
	std::optional<size_t> Take(double nowMs, const OpenSpot& open) {
		if (Left(nowMs) != 0.0) return std::nullopt;
		if (!m_before) m_before = open;
		return std::exchange(m_waiting, std::nullopt);
	}

	// The line is open, and the rows moved. under: the closed line that slid under the chip. It does not wait to open until
	// the pointer moves (PointerMoved) or is over another; otherwise one row after another would open under a pointer at rest.
	void Opened(std::optional<size_t> under) {
		m_waiting.reset();
		m_slidUnder = under;
	}

	// The pointer moved away from where it was when the line opened, by more than a hand at rest does. Over comes next.
	void PointerMoved() { m_slidUnder.reset(); }

	// The drag is over. Gives back what was open before it, for a drag that dropped nothing; nothing when no line opened
	// by itself.
	std::optional<OpenSpot> End() {
		m_waiting.reset();
		m_slidUnder.reset();
		return std::exchange(m_before, std::nullopt);
	}

private:
	std::optional<size_t> m_waiting;
	double m_sinceMs = 0;
	std::optional<size_t> m_slidUnder;
	std::optional<OpenSpot> m_before;
};
