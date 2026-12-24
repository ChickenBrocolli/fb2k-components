#include "stdafx.h"

#include "view/playlist_view_internal.h"

// A tooltip shows over text that does not fit, in a track cell, on a group header or on a label row. Only for a track
// cell is the list control asked: it takes a row to include its label rows, and looks through the pinned header at the
// row under it. A group header and a label row are measured here. The Duration cell of the playing track gets no
// tooltip: its text changes every second, and a tooltip would keep the old text over it.
bool PlaylistView::GetTooltipData(CPoint pointAbs, pfc::string_base& text, CRect& rect, CFontHandle& font) const {
	const PanelPart part = PartAt(PointAbsToClient(pointAbs));
	bool found = false;
	if (part.kind == PanelPartKind::GroupHeader) {
		found = GetHeaderLineTooltip(part.item, pointAbs, text, rect, font);
	} else if (part.kind == PanelPartKind::LabelLine) {
		found = GetLabelLineTooltip(part.item, pointAbs, text, rect, font);
	} else if (part.kind == PanelPartKind::TrackCell && !IsPlayingDurationCell(part.item, part.column)) {
		found = __super::GetTooltipData(pointAbs, text, rect, font) && !text.is_empty();
		// The cell's tooltip covers the track row, not the label rows above it.
		if (found) rect.top += LabelLinesAbove(part.item) * GetItemHeight();
	}
	if (!found) return false;
	m_tooltipText = pfc::stringcvt::string_wide_from_utf8(text.c_str()).get_ptr();
	return true;
}

// The list control would measure a header as one text in its own header font against the whole header, summary
// included, and miss a title cut short before its summary. Here the line under the pointer gets a tooltip when its text
// is cut where it is painted (SplitLine, TextCutOff), and the tooltip goes over it.
bool PlaylistView::GetHeaderLineTooltip(size_t baseItem, CPoint pointAbs, pfc::string_base& text, CRect& rect, CFontHandle& font) const {
	CRect header;
	if (baseItem >= m_groups.ItemCount() || !GetGroupHeaderRectAbs2(baseItem, header)) return false;
	const GroupModel::Album& album = m_groups.AlbumAt(m_groups.AlbumIndexOf(baseItem));
	const std::vector<std::string> lines = SplitKeyParts(album.key);
	const int linesTop = header.top + Scaled(kBlockGap);
	const std::vector<int>& heights = CurrentHeaderLayout().heights;
	const size_t line = HeaderLineAt(heights, static_cast<int>(pointAbs.y) - linesTop);
	if (line >= lines.size()) return false;
	const std::string shown = WithoutColorMarks(lines[line]);
	if (shown.empty()) return false;
	int lineTop = linesTop;
	for (size_t above = 0; above < line; ++above) lineTop += heights[above];
	const CRect lineAbs(header.left, lineTop, header.right, lineTop + heights[line]);
	CRect textRect = GetItemTextRect(RectAbsToClient(lineAbs));
	CWindowDC dc(m_hWnd);
	SelectObjectScope fontScope(dc, HeaderLineFont(line));
	const int textWidth = m_text.Width(dc.m_hDC, View(pfc::stringcvt::string_os_from_utf8(shown.c_str())));
	SplitLine(dc.m_hDC, WithoutColorMarks(album.EndOfLine(line)), textWidth, textRect);
	CRect client;
	GetClientRect(client);
	if (!TextCutOff(textWidth, { textRect.left, textRect.right }, client.right)) return false;
	text = shown.c_str();
	font = HeaderLineFont(line);
	rect = lineAbs;
	// The first line's tooltip starts at the top of the header, gap included, as the list control places a header's.
	if (line == 0) rect.top = header.top;
	return true;
}

// A label row the same way: measured where RenderSubgroupLabels paints it, in the list font, with its right end. The
// tooltip goes over the track columns the row spans, as a cell's goes over its cell.
bool PlaylistView::GetLabelLineTooltip(size_t item, CPoint pointAbs, pfc::string_base& text, CRect& rect, CFontHandle& font) const {
	const std::span<const GroupModel::LabelLine> lines = m_groups.LabelLinesOf(item);
	const int rowHeight = GetItemHeight();
	const CRect itemRect = GetItemRect(item);
	const int y = PointAbsToClient(pointAbs).y;
	if (rowHeight <= 0 || y < itemRect.top) return false;
	const size_t line = static_cast<size_t>((y - itemRect.top) / rowHeight);
	if (line >= lines.size()) return false;
	const std::string shown = WithoutColorMarks(lines[line].text);
	if (shown.empty()) return false;
	const std::vector<int> order = GetColumnOrderArray();
	std::vector<int> widths;
	for (const int column : order) widths.push_back(static_cast<int>(GetSubItemWidth(static_cast<size_t>(column))));
	const std::optional<std::pair<size_t, size_t>> run = WidestTrackRun(order, widths);
	if (!run) return false;
	const int top = itemRect.top + static_cast<int>(line) * rowHeight;
	const CRect runRect(GetSubItemRect(item, static_cast<size_t>(order[run->first])).left, top, GetSubItemRect(item, static_cast<size_t>(order[run->second])).right, top + rowHeight);
	const int padding = static_cast<int>(GetColumnSpacing());
	CRect textRect(runRect.left + padding, top, runRect.right - padding, top + rowHeight);
	CWindowDC dc(m_hWnd);
	SelectObjectScope fontScope(dc, static_cast<HGDIOBJ>(GetFont()));
	const int textWidth = m_text.Width(dc.m_hDC, View(pfc::stringcvt::string_os_from_utf8(shown.c_str())));
	SplitLine(dc.m_hDC, WithoutColorMarks(lines[line].end), textWidth, textRect);
	CRect client;
	GetClientRect(client);
	if (!TextCutOff(textWidth, { textRect.left, textRect.right }, client.right)) return false;
	text = shown.c_str();
	font = GetFont();
	rect = RectClientToAbs(runRect);
	return true;
}

// The tooltip draws itself as usual. Then its text area is covered with its own background again and the text is
// drawn through the painter, in the tooltip's own colours, so it matches the cell it repeats.
LRESULT PlaylistView::DrawTooltip(NMTTCUSTOMDRAW& draw) {
	switch (draw.nmcd.dwDrawStage) {
	case CDDS_PREPAINT:
		return CDRF_NOTIFYPOSTPAINT;
	case CDDS_POSTPAINT: {
		if (m_tooltipText.empty()) return CDRF_DODEFAULT;
		CWindow tooltip(draw.nmcd.hdr.hwndFrom);
		CRect textRect;
		tooltip.GetWindowRect(textRect);
		tooltip.SendMessage(TTM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&textRect));
		tooltip.ScreenToClient(textRect);
		CRect client;
		tooltip.GetClientRect(client);

		CDCHandle dc(draw.nmcd.hdc);
		DCStateScope state(dc);
		COLORREF color = static_cast<COLORREF>(tooltip.SendMessage(TTM_GETTIPTEXTCOLOR));
		if (HTHEME theme = OpenThemeData(tooltip, L"Tooltip")) {
			DrawThemeBackground(theme, dc, TTP_STANDARD, TTSS_NORMAL, client, textRect);
			GetThemeColor(theme, TTP_STANDARD, TTSS_NORMAL, TMT_TEXTCOLOR, &color);
			CloseThemeData(theme);
		} else {
			dc.FillSolidRect(textRect, static_cast<COLORREF>(tooltip.SendMessage(TTM_GETTIPBKCOLOR)));
		}
		dc.SelectFont(reinterpret_cast<HFONT>(tooltip.SendMessage(WM_GETFONT)));
		dc.SetTextColor(color);
		dc.SetBkMode(TRANSPARENT);
		m_text.Draw(dc, m_tooltipText, textRect, TextPainter::Align::Left, false);
		return CDRF_DODEFAULT;
	}
	default:
		return CDRF_DODEFAULT;
	}
}
