#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

// How each text line beside a cover is drawn, within one group (one header) whose cover splits into several covers.
// Standard library only, so the unit tests build without the foobar2000 SDK.
//
// Dimmed: from the second cover on, a line whose value is the same as that line's on the cover directly above is drawn
// paler, so the lines that changed stand out. The lines keep their places. The first cover is never dimmed.

enum class CoverLineLook : unsigned char { Normal, Dimmed };

// How far a dimmed line's colour goes from the text colour toward the background. Half the way leaves half the contrast,
// so the difference shows where the text colour is pale already, and in dark themes, where the text gets darker.
constexpr int kDimmedCoverLinePercent = 50;

// covers holds, per cover of the group from the top, the shown value of each line. A line has the same index on every
// cover; a line a cover has no value for reads as empty. Each cover gets a look for every line any cover has.
inline std::vector<std::vector<CoverLineLook>> CoverLineLooks(const std::vector<std::vector<std::string>>& covers) {
	size_t lineCount = 0;
	for (const std::vector<std::string>& cover : covers) lineCount = (std::max)(lineCount, cover.size());
	const std::string empty;
	const auto value = [&](size_t cover, size_t line) -> const std::string& { return line < covers[cover].size() ? covers[cover][line] : empty; };
	std::vector<std::vector<CoverLineLook>> looks(covers.size(), std::vector<CoverLineLook>(lineCount, CoverLineLook::Normal));
	for (size_t line = 0; line < lineCount; ++line) {
		for (size_t cover = 1; cover < covers.size(); ++cover) {
			if (value(cover, line) == value(cover - 1, line)) looks[cover][line] = CoverLineLook::Dimmed;
		}
	}
	return looks;
}

// The look of a line, Normal for a line past the end (a cover laid out before its looks were worked out).
inline CoverLineLook LookOfLine(const std::vector<CoverLineLook>& looks, size_t line) {
	return line < looks.size() ? looks[line] : CoverLineLook::Normal;
}
