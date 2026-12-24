#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// What a click on the preset editor's preview picks on the right, and what "N splits ›" flashes. Standard library only,
// so the unit tests build without the foobar2000 SDK.

// The parts of the preview a click can land on. RightEnd: the text at the right end of a header or a label row.
enum class PreviewSpot { Header, Cover, CoverText, Label, RightEnd };

// A line to open, the Image row of the Cover part, or nothing.
struct PreviewPick {
	enum class Kind { Nothing, Line, ImageRow };
	Kind kind = Kind::Nothing;
	size_t line = SIZE_MAX;

	bool operator==(const PreviewPick& other) const { return kind == other.kind && line == other.line; }
};

// line is the editor's line the spot shows, SIZE_MAX for none; lineCount how many lines the editor has. A cover picks
// the Image row, which only the Visual view can select: in the Code view it opens coverKeyLine, the cover's unit.
inline PreviewPick PickOfSpot(PreviewSpot spot, size_t line, size_t lineCount, bool codeView, size_t coverKeyLine) {
	if (spot == PreviewSpot::Cover) {
		if (!codeView) return { PreviewPick::Kind::ImageRow, SIZE_MAX };
		line = coverKeyLine;
	}
	if (line >= lineCount) return {};
	return { PreviewPick::Kind::Line, line };
}

// The text rows of a split cover that "N splits ›" flashes: those that differ from the cover above, the rows not dimmed
// (cover_line_looks.h). Empty when every row is the same: then the cover picture's outline flashes.
inline std::vector<size_t> RowsThatFlash(const std::vector<bool>& dimmed) {
	std::vector<size_t> rows;
	for (size_t row = 0; row < dimmed.size(); ++row) {
		if (!dimmed[row]) rows.push_back(row);
	}
	return rows;
}
