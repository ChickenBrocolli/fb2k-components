#include "stdafx.h"

#include "view/playlist_view_internal.h"

// With DirectWrite the header's own title text is cleared, and each title is drawn after Windows has drawn the item's
// background, hover and sort arrow, so titles go through the same painter as the rest of the panel and show colour
// emoji. The list control keeps its own copy of every title (GetColumnText) and never reads the header's text back.
// With GDI, which Automatic picks under Wine, the header writes its own titles: Wine does not let the panel draw over the
// item, and cleared titles would stay blank.
void PlaylistView::ClearHeaderTitles() {
	CHeaderCtrl header = GetHeaderCtrl();
	const bool painterDraws = UseDirectWrite();
	const int count = header.GetItemCount();
	for (int index = 0; index < count; ++index) {
		pfc::string8 title;
		if (!painterDraws && static_cast<size_t>(index) < GetColumnCount()) GetColumnText(static_cast<size_t>(index), title);
		const pfc::stringcvt::string_os_from_utf8 wide(title);
		HDITEM item = {};
		item.mask = HDI_TEXT;
		item.pszText = const_cast<LPWSTR>(wide.get_ptr());
		header.SetItem(index, &item);
	}
}

LRESULT PlaylistView::OnChildCustomDraw(int, LPNMHDR header, BOOL& handled) {
	const bool fromHeader = IsHeaderEnabled() && header->hwndFrom == GetHeaderCtrl().m_hWnd;
	// A fading sort arrow is drawn over the header with GDI too.
	if (fromHeader && (UseDirectWrite() || m_sortArrowFadeStart)) return DrawHeaderItem(*reinterpret_cast<NMCUSTOMDRAW*>(header));
	// With GDI the header and the tooltip draw their text themselves (ClearHeaderTitles).
	if (!UseDirectWrite()) {
		handled = FALSE;
		return 0;
	}
	wchar_t className[32] = {};
	if (GetClassNameW(header->hwndFrom, className, 32) && wcscmp(className, TOOLTIPS_CLASSW) == 0) {
		return DrawTooltip(*reinterpret_cast<NMTTCUSTOMDRAW*>(header));
	}
	handled = FALSE;
	return 0;
}

LRESULT PlaylistView::DrawHeaderItem(NMCUSTOMDRAW& draw) {
	switch (draw.dwDrawStage) {
	case CDDS_PREPAINT:
		return CDRF_NOTIFYITEMDRAW;
	case CDDS_ITEMPREPAINT:
		// With GDI the header writes its titles, in the colour libPPUI's dark mode sets here when the panel does not take
		// over this notice. While a sort arrow fades the panel does, so it sets that colour itself.
		if (!UseDirectWrite()) ::SetTextColor(draw.hdc, HeaderTitleColor());
		return CDRF_NOTIFYPOSTPAINT;
	case CDDS_ITEMPOSTPAINT: {
		const size_t column = static_cast<size_t>(draw.dwItemSpec);
		if (column >= GetColumnCount()) return CDRF_DODEFAULT;
		if (UseDirectWrite()) DrawHeaderTitle(CDCHandle(draw.hdc), column, draw.rc);
		DrawFadingSortArrow(CDCHandle(draw.hdc), column, draw.rc);
		return CDRF_DODEFAULT;
	}
	default:
		return CDRF_DODEFAULT;
	}
}

// The list control gives the column titles the "ItemsView" theme when it leaves dark mode, but never when it starts
// light, so after Dark > Light the titles would be the grey of Explorer's column headers until a restart. Here the
// header goes back to the theme it starts with. In dark mode, and in the retro look, the list control's theme stays.
void PlaylistView::RefreshDarkMode() {
	__super::RefreshDarkMode();
	if (!IsHeaderEnabled() || GetDarkMode() || GetDarkModeParam().IsRetroLight()) return;
	CHeaderCtrl header = GetHeaderCtrl();
	SetWindowTheme(header, nullptr, nullptr);
	header.Invalidate();
}

// The colour the header itself would use: the dark scheme's (as libPPUI's dark mode sets it), else the theme's.
COLORREF PlaylistView::HeaderTitleColor() const {
	COLORREF color = GetSysColor(COLOR_BTNTEXT);
	if (GetDarkMode()) {
		color = 0xdedede;
	} else if (HTHEME theme = OpenThemeData(GetHeaderCtrl(), L"Header")) {
		GetThemeColor(theme, HP_HEADERITEM, HIS_NORMAL, TMT_TEXTCOLOR, &color);
		CloseThemeData(theme);
	}
	return color;
}

void PlaylistView::DrawHeaderTitle(CDCHandle dc, size_t column, const CRect& itemRect) {
	pfc::string8 title;
	GetColumnText(column, title);
	if (title.is_empty()) return;
	CHeaderCtrl header = GetHeaderCtrl();
	DCStateScope state(dc);
	dc.SelectFont(header.GetFont());
	dc.SetTextColor(HeaderTitleColor());
	dc.SetBkMode(TRANSPARENT);
	// Windows puts a header title three edge widths in from each side.
	const int margin = 3 * GetSystemMetrics(SM_CXEDGE);
	CRect textRect(itemRect);
	textRect.DeflateRect(margin, 0);
	const pfc::stringcvt::string_os_from_utf8 wide(title);
	m_text.Draw(dc, View(wide), textRect, AlignOfColumnFormat(GetColumnFormat(column)), true);
}

// While columns move, the header window is painted here in full, each title where its column is drawn: the header
// control itself only knows the columns' places. Its custom draw notice cannot do this, because the header paints
// over whatever that draws. The items are drawn with the header's own theme (dark or light), through a buffer.
void PlaylistView::PaintMovingHeader(HWND window) {
	CHeaderCtrl header = window;
	CPaintDC paint(window);
	CRect client;
	header.GetClientRect(client);
	CMemoryDC buffer(paint.m_hDC, client);
	CDCHandle dc(buffer.m_hDC);
	const HTHEME theme = OpenThemeData(header, L"Header");
	const auto drawItem = [&](size_t column, int left, int state) {
		CRect rect;
		if (!header.GetItemRect(static_cast<int>(column), rect) || rect.Width() <= 0) return;
		rect.MoveToX(left);
		const auto draw = [&](CDCHandle target) {
			if (theme) {
				DrawThemeBackground(theme, target, HP_HEADERITEM, state, rect, nullptr);
			} else {
				target.FillSolidRect(rect, GetSysColor(COLOR_BTNFACE));
				target.DrawEdge(rect, state == HIS_PRESSED ? EDGE_SUNKEN : EDGE_RAISED, BF_RECT);
			}
			DrawHeaderTitle(target, column, rect);
		};
		// The lifted title is see-through, as its column below.
		if (state == HIS_PRESSED) DrawSeeThrough(dc, rect, kLiftedColumnOpacity, draw);
		else draw(dc);
	};
	// Right of the last column the header shows an empty item.
	if (theme) DrawThemeBackground(theme, dc, HP_HEADERITEM, HIS_NORMAL, client, nullptr);
	else dc.FillSolidRect(client, GetSysColor(COLOR_BTNFACE));
	const std::optional<size_t> lifted = LiftedColumn();
	for (const int column : GetColumnOrderArray()) {
		if (lifted && static_cast<size_t>(column) == *lifted) continue;
		CRect rect;
		header.GetItemRect(column, rect);
		drawItem(static_cast<size_t>(column), rect.left + ColumnOffset(static_cast<size_t>(column)), HIS_NORMAL);
	}
	if (lifted) {
		CRect rect;
		header.GetItemRect(static_cast<int>(*lifted), rect);
		drawItem(*lifted, rect.left + ColumnOffset(*lifted), HIS_PRESSED);
	}
	if (theme) CloseThemeData(theme);
}
