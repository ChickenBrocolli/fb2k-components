#pragma once

#include <algorithm>
#include <cmath>

#include "common/effects.h"

// A line of text longer than its place, moved to the left until its end shows and back, over and over: the cover text
// line under the pointer. Standard library only, so the unit tests build without the foobar2000 SDK.
//
// One round: the text moves at a steady speed until its end shows, rests there, slides back to its start, rests again,
// and the next round begins. Where the text is depends only on the time since it began, not on how often it is drawn.

struct TextFlowTiming {
	double pixelsPerMs = 0;
	double endRestMs = 0;
	double backMs = 0;
	double startRestMs = 0;
};

// Speed at 96 DPI, about seven characters a second in a usual list font.
constexpr double kTextFlowPixelsPerSecond = 50;

inline TextFlowTiming TextFlowTimingAt(int dpi) {
	return { kTextFlowPixelsPerSecond * dpi / 96 / 1000, 1500, 400, 1500 };
}

struct TextFlowFrame {
	// How far to the left the text is drawn, from 0 to the distance.
	int offset = 0;
	bool moving = false;
	// While the text rests: how long until it moves again.
	double restLeftMs = 0;
};

// distance: how much wider the text is than its place. Text that fits stays still.
inline TextFlowFrame TextFlowAt(double elapsedMs, int distance, const TextFlowTiming& timing) {
	if (distance <= 0 || timing.pixelsPerMs <= 0) return {};
	const double moveMs = distance / timing.pixelsPerMs;
	const double restEnds = moveMs + timing.endRestMs;
	const double backEnds = restEnds + timing.backMs;
	const double round = backEnds + timing.startRestMs;
	const double t = std::fmod((std::max)(0.0, elapsedMs), round);
	if (t < moveMs) return { static_cast<int>(std::lround(t * timing.pixelsPerMs)), true, 0 };
	if (t < restEnds) return { distance, false, restEnds - t };
	if (t < backEnds) return { static_cast<int>(std::lround(distance * (1 - EaseInOut(Progress(restEnds, t, timing.backMs))))), true, 0 };
	return { 0, false, round - t };
}
