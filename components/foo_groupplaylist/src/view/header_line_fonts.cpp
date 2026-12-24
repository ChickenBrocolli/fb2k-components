#include "stdafx.h"

#include "view/header_line_fonts.h"

bool HeaderLineFonts::Use(HFONT base, int dpi) {
	LOGFONTW logFont = {};
	if (base) ::GetObjectW(base, sizeof(logFont), &logFont);
	if (base == m_base && dpi == m_dpi && memcmp(&logFont, &m_baseLogFont, sizeof(logFont)) == 0) return false;
	m_base = base;
	m_baseLogFont = logFont;
	m_dpi = dpi;
	m_made.clear();
	return true;
}

HFONT HeaderLineFonts::Font(HeaderLineStyle style) {
	if (style.IsPlain() || !m_base) return m_base;
	CFont& font = MadeFor(style).font;
	if (font.IsNull()) {
		LOGFONTW logFont = m_baseLogFont;
		logFont.lfHeight = HeaderLineFontHeight(logFont.lfHeight, style.percent, m_dpi);
		logFont.lfWeight = HeaderLineFontWeight(logFont.lfWeight, style.bold);
		if (!font.CreateFontIndirect(&logFont)) return m_base;
	}
	return font;
}

// The text cell as libPPUI measures a font for its row heights (GetFontHeight).
int HeaderLineFonts::CellHeight(HeaderLineStyle style) {
	const HFONT font = Font(style);
	Made& made = MadeFor(style);
	if (made.cellHeight == 0) {
		CDC dc;
		dc.CreateCompatibleDC(nullptr);
		const HFONT old = dc.SelectFont(font);
		TEXTMETRICW metrics = {};
		dc.GetTextMetrics(&metrics);
		dc.SelectFont(old);
		made.cellHeight = metrics.tmHeight;
	}
	return made.cellHeight;
}
