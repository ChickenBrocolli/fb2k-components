#pragma once

#include <map>

#include "groups/header_line_style.h"

// The fonts of a group header's lines, made from the header font of the settings by their size and bold
// (header_line_style.h), with their heights. The panel and the preset editor's preview both draw header lines with these.
class HeaderLineFonts {
public:
	// Takes the header font, not owned, at dpi. Returns false when it is the same font as before (by its LOGFONT and
	// handle) and the fonts made from it still hold.
	bool Use(HFONT base, int dpi);
	// The header font itself for a plain line.
	HFONT Font(HeaderLineStyle style);
	// The height of its text cell.
	int CellHeight(HeaderLineStyle style);

private:
	struct Made {
		CFont font;
		// 0 until measured.
		int cellHeight = 0;
	};
	Made& MadeFor(HeaderLineStyle style) { return m_made[style.percent * 2 + (style.bold ? 1 : 0)]; }

	HFONT m_base = nullptr;
	LOGFONTW m_baseLogFont = {};
	int m_dpi = 96;
	// By size and bold; a preset uses a few of them.
	std::map<int, Made> m_made;
};
