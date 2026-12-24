#include "stdafx.h"

#include <algorithm>
#include <initializer_list>
#include <vector>

#include "controls/ui_kit.h"
#include "controls/ui_spacing.h"

COLORREF FoobarHighlightColor() {
	const ui_config_manager::ptr colors = ui_config_manager::tryGet();
	return colors.is_valid() ? colors->getSysColor(COLOR_HOTLIGHT) : GetSysColor(COLOR_HOTLIGHT);
}

COLORREF BlendColor(COLORREF a, COLORREF b, double shareOfA) {
	const auto mix = [shareOfA](int x, int y) { return static_cast<BYTE>(x * shareOfA + y * (1 - shareOfA) + 0.5); };
	return RGB(mix(GetRValue(a), GetRValue(b)), mix(GetGValue(a), GetGValue(b)), mix(GetBValue(a), GetBValue(b)));
}

// Light: the mock-up's colours. Dark: the same hues on a dark box, lighter so they read.
UiPalette MakeUiPalette(bool dark) {
	UiPalette p{};
	if (!dark) {
		p.page = RGB(0xf3, 0xf3, 0xf3);
		p.box = RGB(0xff, 0xff, 0xff);
		p.border = RGB(0xd0, 0xd0, 0xd0);
		p.text = RGB(0x1e, 0x1e, 0x1e);
		p.muted = RGB(0x6e, 0x6e, 0x6e);
		p.header = RGB(0x1f, 0x6f, 0xd0);
		p.accent = p.header;
		p.cover = RGB(0x7a, 0x4f, 0xc9);
		p.label = RGB(0x1c, 0x8a, 0x5a);
		p.fieldChip = RGB(0xec, 0xee, 0xf1);
		p.fieldChipBorder = RGB(0xc4, 0xc6, 0xcc);
		p.textChip = p.box;
		p.textChipBorder = RGB(0xa9, 0xa9, 0xb4);
		p.codeChip = p.fieldChip;
		p.codeChipBorder = p.fieldChipBorder;
		p.chipSelected = RGB(0x5b, 0x5f, 0x6a);
		p.highlight = RGB(0xe0, 0x9a, 0x2c);
		p.bandBorder = RGB(0xd0, 0x8a, 0x2b);
		p.bandFill = RGB(0xff, 0xf7, 0xea);
		p.perTrackFill = RGB(0xff, 0xe7, 0xbf);
		p.shadowAlpha = 64;
		p.button = RGB(0xff, 0xff, 0xff);
		p.buttonHot = RGB(0xf0, 0xf5, 0xfb);
		p.buttonPressed = RGB(0xd6, 0xe2, 0xf2);
		p.buttonBorder = RGB(0xc4, 0xc4, 0xc4);
		p.buttonOn = RGB(0xdc, 0xea, 0xfb);
		p.buttonOnBorder = RGB(0x8f, 0xb7, 0xe6);
		p.danger = RGB(0xc0, 0x20, 0x20);
		p.faint = RGB(0xa5, 0xa5, 0xa5);
		p.tickBorder = RGB(0x76, 0x76, 0x76);
		p.cross = RGB(0x80, 0x80, 0x80);
		p.offFill = BlendColor(p.page, p.box, 0.6);
		p.offText = p.muted;
		p.dock = RGB(0xfa, 0xfa, 0xfb);
		return p;
	}
	p.dark = true;
	p.page = RGB(0x1c, 0x1c, 0x1c);
	p.box = RGB(0x2a, 0x2a, 0x2a);
	p.border = RGB(0x46, 0x46, 0x46);
	p.text = RGB(0xe8, 0xe8, 0xe8);
	p.muted = RGB(0xb4, 0xb4, 0xb4);
	p.header = RGB(0x6a, 0xa8, 0xff);
	p.accent = p.header;
	p.cover = RGB(0xb2, 0x8c, 0xff);
	p.label = RGB(0x4f, 0xc5, 0x8e);
	p.fieldChip = RGB(0x3a, 0x3c, 0x41);
	p.fieldChipBorder = RGB(0x5c, 0x5f, 0x66);
	p.textChip = p.box;
	p.textChipBorder = RGB(0x9a, 0x9a, 0xa4);
	p.codeChip = p.fieldChip;
	p.codeChipBorder = p.fieldChipBorder;
	p.chipSelected = RGB(0xc8, 0xcc, 0xd4);
	p.highlight = RGB(0xf0, 0xa8, 0x40);
	p.bandBorder = RGB(0xc8, 0x8a, 0x3a);
	p.bandFill = BlendColor(p.highlight, p.box, 0.12);
	p.perTrackFill = BlendColor(p.highlight, p.box, 0.3);
	p.shadowAlpha = 200;
	p.button = RGB(0x33, 0x33, 0x33);
	p.buttonHot = RGB(0x3d, 0x3d, 0x3d);
	p.buttonPressed = RGB(0x24, 0x24, 0x24);
	p.buttonBorder = RGB(0x58, 0x58, 0x58);
	p.buttonOn = BlendColor(p.header, p.box, 0.3);
	p.buttonOnBorder = BlendColor(p.header, p.box, 0.7);
	p.danger = RGB(0xff, 0x6b, 0x6b);
	p.faint = RGB(0x8c, 0x8c, 0x8c);
	p.tickBorder = p.faint;
	p.cross = RGB(0xa8, 0xa8, 0xa8);
	p.offFill = p.page;
	p.offText = BlendColor(p.muted, p.page, 0.6);
	p.dock = RGB(0x27, 0x27, 0x28);
	return p;
}

namespace {

int LineHeightOf(HWND window, HFONT font) {
	CClientDC dc(window);
	const HFONT old = dc.SelectFont(font);
	TEXTMETRIC tm = {};
	dc.GetTextMetrics(&tm);
	dc.SelectFont(old);
	return tm.tmHeight + tm.tmExternalLeading;
}

void MakeFont(CFont& font, LOGFONTW face, double scale, LONG weight) {
	if (!font.IsNull()) font.DeleteObject();
	face.lfHeight = static_cast<LONG>(std::lround(face.lfHeight * scale));
	face.lfWeight = weight;
	font.CreateFontIndirect(&face);
}

bool HasFontFamily(const wchar_t* name) {
	CClientDC screen(nullptr);
	LOGFONTW wanted = {};
	wanted.lfCharSet = DEFAULT_CHARSET;
	wcsncpy_s(wanted.lfFaceName, name, _TRUNCATE);
	bool found = false;
	EnumFontFamiliesExW(screen, &wanted, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found) -> int {
		*reinterpret_cast<bool*>(found) = true;
		return 0;
	}, reinterpret_cast<LPARAM>(&found), 0);
	return found;
}

// Whether the font has a glyph of its own for every one of the characters.
bool HasGlyphs(HFONT font, std::initializer_list<wchar_t> characters) {
	CClientDC screen(nullptr);
	const HFONT old = screen.SelectFont(font);
	const std::wstring text(characters);
	std::vector<WORD> glyphs(text.size());
	const bool all = GetGlyphIndicesW(screen, text.c_str(), static_cast<int>(text.size()), glyphs.data(), GGI_MARK_NONEXISTING_GLYPHS) != GDI_ERROR
		&& std::find(glyphs.begin(), glyphs.end(), static_cast<WORD>(0xFFFF)) == glyphs.end();
	screen.SelectFont(old);
	return all;
}

} // namespace

void UiFonts::Create(HWND window, const LOGFONTW& panelTrack, const LOGFONTW& panelHeader, HFONT text) {
	CClientDC screen(nullptr);
	scale = screen.GetDeviceCaps(LOGPIXELSY) / 96.0;
	// Windows' message font, which its own dialogs use; the stock dialog font if Windows gives none.
	NONCLIENTMETRICSW metrics = {};
	metrics.cbSize = sizeof(metrics);
	LOGFONTW message = {};
	if (text) ::GetObjectW(text, sizeof(message), &message);
	else if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, metrics.cbSize, &metrics, 0) && metrics.lfMessageFont.lfFaceName[0]) message = metrics.lfMessageFont;
	else ::GetObjectW(GetStockObject(DEFAULT_GUI_FONT), sizeof(message), &message);
	MakeFont(normal, message, 1.0, message.lfWeight);
	MakeFont(bold, message, 1.0, FW_SEMIBOLD);
	MakeFont(caption, message, 8.0 / 9.0, message.lfWeight);
	lineHeight = LineHeightOf(window, normal);
	// Windows names no fixed-pitch font for dialogs, so these are tried in turn; Cascadia Mono comes with Windows 11.
	// Mono, not Code: Code joins "<=" or "->" into one sign, and in a pattern < and > are letters of their own. Where none
	// is installed (Wine), the pitch alone asks for a fixed-pitch face.
	LOGFONTW fixed = message;
	fixed.lfPitchAndFamily = FIXED_PITCH | FF_MODERN;
	fixed.lfFaceName[0] = 0;
	for (const wchar_t* face : { L"Cascadia Mono", L"Consolas", L"Courier New" }) {
		if (!HasFontFamily(face)) continue;
		wcsncpy_s(fixed.lfFaceName, face, _TRUNCATE);
		break;
	}
	MakeFont(code, fixed, 1.0, FW_NORMAL);

	MakeFont(track, panelTrack, 1.0, panelTrack.lfWeight);
	MakeFont(trackBold, panelTrack, 1.0, FW_BOLD);
	MakeFont(header, panelHeader, 1.0, panelHeader.lfWeight);
	trackLineHeight = LineHeightOf(window, track);
	headerLineHeight = LineHeightOf(window, header);

	if (!icons.IsNull()) icons.DeleteObject();
	for (const wchar_t* face : { L"Segoe Fluent Icons", L"Segoe MDL2 Assets" }) {
		if (!HasFontFamily(face)) continue;
		LOGFONTW icon = {};
		icon.lfHeight = -Px(16);
		icon.lfWeight = FW_NORMAL;
		icon.lfCharSet = DEFAULT_CHARSET;
		icon.lfQuality = CLEARTYPE_QUALITY;
		wcsncpy_s(icon.lfFaceName, face, _TRUNCATE);
		icons.CreateFontIndirect(&icon);
		break;
	}
	viewIcons = icons.m_hFont && HasGlyphs(icons, { UiFonts::kBlocksIcon[0], UiFonts::kCodeIcon[0] });
}

COLORREF DialogTextBackground(HWND control) {
	CClientDC dc(control);
	dc.SetBkColor(GetSysColor(COLOR_BTNFACE));
	::SendMessage(::GetParent(control), WM_CTLCOLORSTATIC, reinterpret_cast<WPARAM>(dc.m_hDC), reinterpret_cast<LPARAM>(control));
	return dc.GetBkColor();
}

int TextWidth(CDCHandle dc, HFONT font, const std::wstring& text) {
	const HFONT old = dc.SelectFont(font);
	CSize size;
	dc.GetTextExtent(text.c_str(), static_cast<int>(text.size()), &size);
	dc.SelectFont(old);
	return size.cx;
}

int WrappedTextHeight(CDCHandle dc, HFONT font, const std::wstring& text, int width) {
	if (text.empty()) return 0;
	const HFONT old = dc.SelectFont(font);
	CRect rect(0, 0, (std::max)(width, 1), 0);
	dc.DrawText(text.c_str(), static_cast<int>(text.size()), rect, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
	dc.SelectFont(old);
	return rect.Height();
}

void DrawTextIn(CDCHandle dc, HFONT font, COLORREF color, const std::wstring& text, CRect rect, UINT format) {
	const HFONT old = dc.SelectFont(font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(color);
	dc.DrawText(text.c_str(), static_cast<int>(text.size()), rect, format | DT_NOPREFIX);
	dc.SelectFont(old);
}

void DrawCheckMark(CDCHandle dc, const CRect& square, COLORREF color, int thickness) {
	const double w = square.Width();
	const double h = square.Height();
	const auto at = [&](double x, double y) { return POINT{ square.left + static_cast<LONG>(std::lround(w * x)), square.top + static_cast<LONG>(std::lround(h * y)) }; };
	// The short stroke down to the corner, then the long one up to the right.
	const POINT points[3] = { at(0.24, 0.52), at(0.42, 0.70), at(0.76, 0.32) };
	LOGBRUSH brush = { BS_SOLID, color, 0 };
	CPen pen(ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_ROUND | PS_JOIN_ROUND, (std::max)(thickness, 1), &brush, 0, nullptr));
	const HPEN old = dc.SelectPen(pen);
	dc.Polyline(points, 3);
	dc.SelectPen(old);
}

void FadeRect(CDCHandle dc, const CRect& rect, COLORREF color, int alpha) {
	if (rect.IsRectEmpty() || alpha <= 0) return;
	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(info.bmiHeader);
	info.bmiHeader.biWidth = 1;
	info.bmiHeader.biHeight = 1;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	void* bits = nullptr;
	CBitmap pixel(CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0));
	if (!pixel || !bits) return;
	*static_cast<DWORD*>(bits) = (GetRValue(color) << 16) | (GetGValue(color) << 8) | GetBValue(color);
	CDC memory;
	memory.CreateCompatibleDC(dc);
	const HBITMAP old = memory.SelectBitmap(pixel);
	const BLENDFUNCTION blend = { AC_SRC_OVER, 0, static_cast<BYTE>((std::min)(alpha, 255)), 0 };
	dc.AlphaBlend(rect.left, rect.top, rect.Width(), rect.Height(), memory, 0, 0, 1, 1, blend);
	memory.SelectBitmap(old);
}

void DrawShadow(CDCHandle dc, const CRect& rect, int size, int alpha) {
	if (size <= 0 || rect.IsRectEmpty()) return;
	// One black pixel, stretched over rings that grow outwards; where the rings overlap, nearer the edge, it is darker.
	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(info.bmiHeader);
	info.bmiHeader.biWidth = 1;
	info.bmiHeader.biHeight = 1;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	void* bits = nullptr;
	CBitmap black(CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0));
	if (!black || !bits) return;
	*static_cast<DWORD*>(bits) = 0;
	CDC memory;
	memory.CreateCompatibleDC(dc);
	const HBITMAP old = memory.SelectBitmap(black);
	const int drop = (std::max)(size / 3, 1);
	const BLENDFUNCTION blend = { AC_SRC_OVER, 0, static_cast<BYTE>((std::clamp)(alpha / size, 4, 255)), 0 };
	for (int ring = size; ring >= 1; --ring) {
		CRect shade = rect;
		shade.InflateRect(ring, ring);
		shade.OffsetRect(0, drop);
		dc.AlphaBlend(shade.left, shade.top, shade.Width(), shade.Height(), memory, 0, 0, 1, 1, blend);
	}
	memory.SelectBitmap(old);
}

void FillRoundRect(CDCHandle dc, const CRect& rect, int radius, COLORREF fill, COLORREF border, bool dashed, int borderWidth) {
	CBrush brush;
	brush.CreateSolidBrush(fill);
	CPen pen;
	pen.CreatePen(dashed ? PS_DOT : PS_SOLID, dashed ? 1 : borderWidth, border);
	const HBRUSH oldBrush = dc.SelectBrush(brush);
	const HPEN oldPen = dc.SelectPen(pen);
	const int oldMode = dc.SetBkMode(TRANSPARENT);
	dc.RoundRect(rect, CPoint(radius * 2, radius * 2));
	dc.SetBkMode(oldMode);
	dc.SelectPen(oldPen);
	dc.SelectBrush(oldBrush);
}

void DrawUiButton(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& rect, const std::wstring& text,
                  UiButtonLook look, bool hot, bool enabled, HFONT font, bool pressed) {
	const bool on = look == UiButtonLook::On;
	COLORREF fill = on ? palette.buttonOn : hot && enabled ? palette.buttonHot : palette.button;
	COLORREF border = on ? palette.buttonOnBorder : look == UiButtonLook::Dashed ? palette.highlight : palette.buttonBorder;
	if (look == UiButtonLook::Dashed) fill = hot && enabled ? palette.buttonHot : palette.box;
	if (pressed && enabled) fill = palette.buttonPressed;
	FillRoundRect(dc, rect, fonts.Px(spacing::kRadius), fill, border, look == UiButtonLook::Dashed);
	DrawTextIn(dc, font ? font : fonts.normal.m_hFont, enabled ? palette.text : palette.DisabledText(fill), text, rect,
		DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
}

void DrawCross(CDCHandle dc, const CRect& rect, int size, COLORREF color, int thickness) {
	const CPoint middle = rect.CenterPoint();
	const int half = size / 2;
	LOGBRUSH brush = { BS_SOLID, color, 0 };
	CPen pen(ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_FLAT, (std::max)(thickness, 1), &brush, 0, nullptr));
	const HPEN old = dc.SelectPen(pen);
	// Each stroke runs one pixel past its end, which GDI leaves out.
	dc.MoveTo(middle.x - half, middle.y - half);
	dc.LineTo(middle.x + half + 1, middle.y + half + 1);
	dc.MoveTo(middle.x - half, middle.y + half);
	dc.LineTo(middle.x + half + 1, middle.y - half - 1);
	dc.SelectPen(old);
}

void DrawRemoveButton(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& rect, bool hot, bool pressed) {
	DrawUiButton(dc, palette, fonts, rect, std::wstring(), UiButtonLook::Normal, hot, true, nullptr, pressed);
	DrawCross(dc, rect, fonts.Px(8), hot ? palette.danger : palette.cross, fonts.Px(1.2));
}

void DrawDownTriangle(CDCHandle dc, const CRect& rect, int width, COLORREF color) {
	const CPoint middle = rect.CenterPoint();
	const int half = (std::max)(width / 2, 2);
	const int height = (std::max)(half, 2);
	const int top = middle.y - height / 2;
	// Row by row, so it is the same at every size and needs no pen or brush.
	for (int row = 0; row < height; ++row) {
		const int reach = half - row * half / height;
		dc.FillSolidRect(CRect(middle.x - reach, top + row, middle.x + reach, top + row + 1), color);
	}
}

namespace {

void ChipColors(const UiPalette& palette, UiChipLook look, COLORREF& fill, COLORREF& border) {
	switch (look) {
	case UiChipLook::Field: fill = palette.fieldChip; border = palette.fieldChipBorder; break;
	case UiChipLook::Text: fill = palette.textChip; border = palette.textChipBorder; break;
	case UiChipLook::PerTrack: fill = palette.perTrackFill; border = palette.highlight; break;
	default: fill = palette.codeChip; border = palette.codeChipBorder; break;
	}
}

HFONT ChipFont(const UiFonts& fonts, UiChipLook look) {
	return look == UiChipLook::Text || look == UiChipLook::Code ? fonts.code.m_hFont : fonts.normal.m_hFont;
}

// The mock-up's spacing: 5 px, the grip (6), 6, the label, 6, the ×, 7.
int ChipTextLeft(const UiFonts& fonts) { return fonts.Px(5) + fonts.Px(6) + fonts.Px(6); }

bool DashedLook(UiChipLook look) { return look == UiChipLook::Text; }

// The grip: two columns of three dots, faint until the mouse is on the chip; a little stronger on a dark page.
void DrawChipGrip(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& rect, COLORREF fill, double strength) {
	const COLORREF dot = BlendColor(palette.text, fill, palette.dark ? (std::min)(strength + 0.15, 1.0) : strength);
	const int dotSize = (std::max)(fonts.Px(2), 1);
	const int gripLeft = rect.left + fonts.Px(5);
	const int gripTop = rect.top + (rect.Height() - fonts.Px(10)) / 2;
	for (int column = 0; column < 2; ++column) {
		for (int row = 0; row < 3; ++row) {
			const int x = gripLeft + column * fonts.Px(3);
			const int y = gripTop + row * fonts.Px(4);
			dc.FillSolidRect(CRect(x, y, x + dotSize, y + dotSize), dot);
		}
	}
}

} // namespace

int UiChipHeight(const UiFonts& fonts) {
	return fonts.lineHeight + fonts.Px(6);
}

namespace {

// A slot keeps a little room on each side; text runs on as it is, its own spaces included.
int PartWidth(CDCHandle dc, const UiFonts& fonts, const UiChipPart& part, UiChipLook look) {
	return part.slot > 0 ? part.slot + fonts.Px(8) : TextWidth(dc, ChipFont(fonts, look), part.text);
}

} // namespace

int UiChipWidth(CDCHandle dc, const UiFonts& fonts, const std::vector<UiChipPart>& parts, UiChipLook look) {
	int width = 0;
	for (const UiChipPart& part : parts) width += PartWidth(dc, fonts, part, look);
	return ChipTextLeft(fonts) + width + fonts.Px(6) + TextWidth(dc, fonts.caption, L"\u00D7") + fonts.Px(7);
}

std::vector<CRect> UiChipPartPlaces(CDCHandle dc, const UiFonts& fonts, const CRect& rect, const std::vector<UiChipPart>& parts, UiChipLook look) {
	std::vector<CRect> places;
	const int cut = (std::max)(0, UiChipWidth(dc, fonts, parts, look) - rect.Width());
	int x = rect.left + ChipTextLeft(fonts);
	const int slotHeight = fonts.lineHeight + fonts.Px(2);
	for (const UiChipPart& part : parts) {
		const int width = PartWidth(dc, fonts, part, look);
		if (part.slot > 0) {
			const int top = rect.top + (rect.Height() - slotHeight) / 2;
			places.emplace_back(x + fonts.Px(4), top, x + fonts.Px(4) + (std::max)(0, part.slot - cut), top + slotHeight);
		} else {
			places.emplace_back(x, rect.top, x + width, rect.bottom);
		}
		x += width;
	}
	return places;
}

CRect UiChipRemoveRect(const UiFonts& fonts, const CRect& chip) {
	return CRect(chip.right - fonts.Px(19), chip.top, chip.right - fonts.Px(2), chip.bottom);
}

void DrawUiChip(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& rect, const std::vector<UiChipPart>& parts,
                UiChipLook look, bool selected, bool hot, bool removeHot, bool off) {
	COLORREF fill;
	COLORREF border;
	ChipColors(palette, look, fill, border);
	// Paled as a field button that cannot be pressed is (DrawUiPaletteChip).
	if (off) {
		fill = BlendColor(fill, palette.box, 0.5);
		border = BlendColor(border, palette.box, 0.5);
	}
	const int radius = fonts.Px(spacing::kRadius);
	if (selected) FillRoundRect(dc, rect, radius, fill, palette.chipSelected, false, fonts.Px(spacing::kFocusBorder));
	else FillRoundRect(dc, rect, radius, fill, border, DashedLook(look));
	DrawChipGrip(dc, palette, fonts, rect, fill, hot ? 0.8 : off ? 0.2 : 0.45);

	const CRect remove = UiChipRemoveRect(fonts, rect);
	const HFONT font = ChipFont(fonts, look);
	const std::vector<CRect> places = UiChipPartPlaces(dc, fonts, rect, parts, look);
	for (size_t index = 0; index < parts.size(); ++index) {
		const UiChipPart& part = parts[index];
		CRect place = places[index];
		if (part.slot > 0) {
			FillRoundRect(dc, place, fonts.Px(spacing::kSmallRadius), palette.box, palette.textChipBorder, true);
			continue;
		}
		place.right = (std::min)(place.right, remove.left);
		if (place.Width() <= 0) break;
		DrawTextIn(dc, font, off ? palette.DisabledText(fill) : part.muted ? palette.muted : palette.text, part.text, place, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
	}
	DrawCross(dc, remove, fonts.Px(6), removeHot ? palette.danger : off ? BlendColor(palette.cross, fill, 0.5) : palette.cross, fonts.Px(1.2));
}

int UiPaletteChipWidth(CDCHandle dc, const UiFonts& fonts, const std::wstring& text, UiChipLook look) {
	return ChipTextLeft(fonts) + TextWidth(dc, ChipFont(fonts, look), text) + fonts.Px(9);
}

void DrawUiPaletteChip(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& rect, const std::wstring& text, UiChipLook look,
                       bool hot, bool enabled) {
	COLORREF fill;
	COLORREF border;
	ChipColors(palette, look, fill, border);
	if (!enabled) {
		fill = BlendColor(fill, palette.box, 0.5);
		border = BlendColor(border, palette.box, 0.5);
	} else if (hot) {
		fill = BlendColor(fill, palette.text, 0.92);
	}
	FillRoundRect(dc, rect, fonts.Px(spacing::kRadius), fill, border, DashedLook(look));
	DrawChipGrip(dc, palette, fonts, rect, fill, !enabled ? 0.2 : hot ? 0.8 : 0.45);
	const CRect place(rect.left + ChipTextLeft(fonts), rect.top, rect.right - fonts.Px(4), rect.bottom);
	DrawTextIn(dc, ChipFont(fonts, look), enabled ? palette.text : palette.DisabledText(fill), text, place, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
}
