#include "stdafx.h"

#include "view/playlist_view_internal.h"

// While columns move, each column of a row is drawn where its column is drawn (ColumnOffset), the lifted one last,
// see-through, on a slightly darker strip with an edge on each side, so it reads as picked up. Where it came from
// stays empty.
void PlaylistView::RenderItemText(t_size item, const CRect& itemRect, const CRect& updateRect, CDCHandle dc, bool allowColors) {
	if (!ColumnsMoving()) {
		__super::RenderItemText(item, itemRect, updateRect, dc, allowColors);
		return;
	}
	SelectObjectScope fontScope(dc, GetFont());
	const std::optional<size_t> lifted = LiftedColumn();
	const auto drawColumn = [&](size_t column, int left) {
		const CRect rect(left, itemRect.top, left + static_cast<int>(GetSubItemWidth(column)), itemRect.bottom);
		CRect update;
		if (rect.Width() <= 0 || !update.IntersectRect(rect, updateRect)) return;
		DCStateScope scope(dc);
		if (dc.IntersectClipRect(rect) == NULLREGION) return;
		if (!lifted || column != *lifted) {
			RenderSubItemText(item, column, rect, update, dc, allowColors);
			return;
		}
		DrawSeeThrough(dc, update, kLiftedColumnOpacity, [&](CDCHandle target) {
			// BlendColor's percentage is the share of its second colour.
			const COLORREF fill = target.GetBkColor();
			const COLORREF text = GetSysColorHook(colorText);
			target.FillSolidRect(rect, PaintUtils::BlendColor(fill, text, 6));
			const COLORREF edge = PaintUtils::BlendColor(fill, text, 30);
			target.FillSolidRect(rect.left, rect.top, 1, rect.Height(), edge);
			target.FillSolidRect(rect.right - 1, rect.top, 1, rect.Height(), edge);
			RenderSubItemText(item, column, rect, update, target, allowColors);
		});
	};
	int x = itemRect.left;
	int liftedPlace = x;
	for (const int column : GetColumnOrderArray()) {
		if (lifted && static_cast<size_t>(column) == *lifted) liftedPlace = x;
		else drawColumn(static_cast<size_t>(column), x + ColumnOffset(static_cast<size_t>(column)));
		x += static_cast<int>(GetSubItemWidth(static_cast<size_t>(column)));
	}
	if (lifted) drawColumn(*lifted, liftedPlace + ColumnOffset(*lifted));
}

// The covers and their text move with their columns as the rows do (RenderItemText).
void PlaylistView::RenderGroupOverlay(size_t baseItem, const CRect& groupWhole, const CRect& updateRect, CDCHandle dc) {
	if (!ColumnsMoving()) {
		__super::RenderGroupOverlay(baseItem, groupWhole, updateRect, dc);
		return;
	}
	const std::optional<size_t> lifted = LiftedColumn();
	const auto drawColumn = [&](size_t column, int left) {
		const CRect rect(left, groupWhole.top, left + static_cast<int>(GetSubItemWidth(column)), groupWhole.bottom);
		CRect update;
		if (rect.Width() <= 0 || !update.IntersectRect(rect, updateRect)) return;
		DCStateScope scope(dc);
		if (dc.IntersectClipRect(rect) == NULLREGION) return;
		if (lifted && column == *lifted) {
			DrawSeeThrough(dc, update, kLiftedColumnOpacity, [&](CDCHandle target) { RenderGroupOverlayColumn(baseItem, column, rect, update, target); });
		} else {
			RenderGroupOverlayColumn(baseItem, column, rect, update, dc);
		}
	};
	int x = groupWhole.left;
	int liftedPlace = x;
	for (const int column : GetColumnOrderArray()) {
		if (lifted && static_cast<size_t>(column) == *lifted) liftedPlace = x;
		else drawColumn(static_cast<size_t>(column), x + ColumnOffset(static_cast<size_t>(column)));
		x += static_cast<int>(GetSubItemWidth(static_cast<size_t>(column)));
	}
	if (lifted) drawColumn(*lifted, liftedPlace + ColumnOffset(*lifted));
}

// The list control knows one group level. An album is that group. Blocks inside an album
// are laid out here: the last row of a block is made taller to hold the cover and the gap.
PlaylistView::groupID_t PlaylistView::GetItemGroup(t_size item) const {
	// Group 0 everywhere draws no headers at all.
	if (!ShowsGroups() || item >= m_groups.ItemCount()) return 0;
	return m_groups.AlbumIndexOf(item) + 1;
}

// The header as one text, for a screen reader: its lines that show something.
bool PlaylistView::GetGroupHeaderText2(size_t baseItem, pfc::string_base& out) const {
	if (baseItem >= m_groups.ItemCount()) return false;
	const std::vector<std::string> lines = SplitKeyParts(m_groups.AlbumAt(m_groups.AlbumIndexOf(baseItem)).key);
	out.reset();
	for (const std::string& line : lines) {
		const std::string shown = WithoutColorMarks(line);
		if (shown.empty()) continue;
		if (!out.is_empty()) out += " / ";
		out += shown.c_str();
	}
	return true;
}

// The list control spaces rows by the font height plus a fixed margin. The setting adds to that margin.
int PlaylistView::GetItemHeight() const {
	return __super::GetItemHeight() + Scaled(m_settings.rowPadding);
}

// The list control has one header height for the whole list. The preset says how many lines a header has.
int PlaylistView::GetGroupHeaderHeight() const {
	return CurrentHeaderLayout().height + Scaled(kBlockGap);
}

const PlaylistView::HeaderLayout& PlaylistView::CurrentHeaderLayout() const {
	static const std::vector<HeaderLine> kOnePlainLine = { { "", {}, EmptyRightEnd() } };
	const std::vector<HeaderLine>& lines = ShowsGroups() && !ShownPreset().headerLines.empty() ? ShownPreset().headerLines : kOnePlainLine;
	const bool newFonts = m_headerLineFonts.Use(HeaderFont(), m_dpi.cy);
	const bool sameLines = std::equal(lines.begin(), lines.end(), m_headerLayout.lines.begin(), m_headerLayout.lines.end(),
		[](const HeaderLine& line, const HeaderLayout::Line& laid) { return line.style == laid.style && ShowsRightEnd(line.end) == laid.holdsEnd; });
	if (newFonts || !sameLines) {
		std::vector<HeaderLineCell> cells;
		m_headerLayout.lines.clear();
		for (const HeaderLine& line : lines) {
			m_headerLayout.lines.push_back({ line.style, ShowsRightEnd(line.end) });
			cells.push_back({ m_headerLineFonts.CellHeight(line.style), ShowsRightEnd(line.end) });
		}
		m_headerLayout.heights = HeaderLineHeights(cells, m_headerLineFonts.CellHeight({}), Scaled(4));
		m_headerLayout.height = HeaderLinesHeight(m_headerLayout.heights);
	}
	return m_headerLayout;
}

HFONT PlaylistView::HeaderLineFont(size_t line) const {
	const HeaderLayout& layout = CurrentHeaderLayout();
	return m_headerLineFonts.Font(line < layout.lines.size() ? layout.lines[line].style : HeaderLineStyle{});
}

HFONT PlaylistView::HeaderFont() const {
	return m_settings.customHeaderFont && m_headerFont ? static_cast<HFONT>(m_headerFont) : static_cast<HFONT>(GetGroupHeaderFont());
}

// Drawn here in place of the list control's own header text, because that one always uses the list control's header
// font and one line. The lines stack below the gap that parts the header from the group before it.
void PlaylistView::RenderGroupHeaderText2(size_t baseItem, const CRect& headerRect, const CRect&, CDCHandle dc) {
	if (baseItem >= m_groups.ItemCount()) return;
	const GroupModel::Album& album = m_groups.AlbumAt(m_groups.AlbumIndexOf(baseItem));
	const std::vector<std::string> lines = SplitKeyParts(album.key);
	const HeaderLayout& layout = CurrentHeaderLayout();
	dc.SetTextColor(HeaderTextColor());
	int top = headerRect.top + Scaled(kBlockGap);
	for (size_t line = 0; line < lines.size() && line < layout.heights.size() && top < headerRect.bottom; ++line) {
		SelectObjectScope fontScope(dc, HeaderLineFont(line));
		const CRect lineRect(headerRect.left, top, headerRect.right, top + layout.heights[line]);
		// A one-line header with no text still has its rule; among several lines, one with no text is left blank but for
		// its right end.
		RenderHeaderLine(lines[line], WithoutColorMarks(album.EndOfLine(line)), lines.size() == 1, GetItemTextRect(lineRect), dc);
		top = lineRect.bottom;
	}
}

// The summary sits at the right end of a header line or label row, in the track font. The line's text and its rule stop
// before it (SplitHeaderLine). textWidth: the line's text in the font selected into dc. Gives back the summary's place,
// its left and right the same without one, and whether it is cut.
HeaderLineSpans PlaylistView::SplitLine(CDCHandle dc, const std::string& summaryText, int textWidth, CRect& textRect) const {
	const pfc::stringcvt::string_os_from_utf8 summary(summaryText.c_str());
	HeaderLineWidths widths{ textWidth, 0, 0 };
	if (summary.length() > 0) {
		SelectObjectScope summaryFont(dc, static_cast<HFONT>(GetFont()));
		widths.summary = m_text.Width(dc, View(summary));
		widths.shortestSummary = m_text.Width(dc, kShortestRightEnd);
	}
	CRect client;
	GetClientRect(client);
	const HeaderLineSpans spans = SplitHeaderLine({ textRect.left, textRect.right }, client.right, widths, Scaled(8), Scaled(12));
	textRect.right = spans.text.right;
	return spans;
}

// The label, the summary and the rule between them are all centred from top to bottom in textRect (HeaderLineHeights).
void PlaylistView::RenderHeaderLine(const std::string& label, const std::string& summaryText, bool ruleWhenEmpty, CRect textRect, CDCHandle dc) {
	const std::string shown = WithoutColorMarks(label);
	pfc::stringcvt::string_os_from_utf8 text(shown.c_str());
	const int textWidth = m_text.Width(dc, View(text));
	const HeaderLineSpans spans = SplitLine(dc, summaryText, textWidth, textRect);
	const CRect summaryRect(spans.summary.left, textRect.top, spans.summary.right, textRect.bottom);
	if (summaryRect.Width() > 0) {
		SelectObjectScope summaryFont(dc, static_cast<HFONT>(GetFont()));
		m_text.Draw(dc, View(pfc::stringcvt::string_os_from_utf8(summaryText.c_str())), summaryRect, TextPainter::Align::Right, spans.summaryCut);
	}
	if (shown.empty() && !ruleWhenEmpty) return;
	RenderLeftText(label.c_str(), textRect, dc);
	const int ruleGap = textRect.Height() / 2;
	if (textWidth + ruleGap < textRect.Width()) {
		const int y = textRect.CenterPoint().y;
		const COLORREF ruleColor = PaintUtils::BlendColor(HeaderTextColor(), GetSysColorHook(colorBackground), 25);
		PaintUtils::DrawSmoothedLine(dc, CPoint(textRect.left + textWidth + ruleGap, y), CPoint(textRect.right, y), ruleColor, 1.0 * m_dpi.cy / 96.0);
	}
}

void PlaylistView::ListHandleResize() noexcept {
	__super::ListHandleResize();
	CRect client;
	GetClientRect(client);
	// A slide sets widths for the old panel width. A scroll bar coming and going during the slide changes only the height.
	if (client.Width() != m_lastClientWidth) FinishColumnWidthSlide();
	FitTrackColumns();
	if (client.Width() != m_lastClientWidth) {
		m_lastClientWidth = client.Width();
		Invalidate();
	}
}

int PlaylistView::ScreenWidth(WidthAt96Dpi width) const {
	return MulDiv(static_cast<int>(width.value + 0.5f), m_dpi.cx, 96);
}

int PlaylistView::WidthAt96DpiOf(int screenWidth) const {
	return MulDiv(screenWidth, 96, m_dpi.cx);
}

WidthAt96Dpi PlaylistView::ColumnWidthAt96Dpi(size_t column) const {
	return { GetColumnWidthF(column) };
}

int PlaylistView::Scaled(int pixelsAt96Dpi) const {
	return MulDiv(pixelsAt96Dpi, m_dpi.cy, 96);
}

int PlaylistView::LabelLinesAbove(size_t item) const {
	const GroupModel::Label* label = m_groups.LabelAt(item);
	return label ? static_cast<int>(label->lineCount) : 0;
}

// Height of the rows a block holds: one per track, one per subgroup label.
int PlaylistView::BlockRowsHeight(size_t block) const {
	return static_cast<int>(m_groups.BlockSize(block) + m_groups.LabelLinesInBlock(block)) * GetItemHeight();
}

int PlaylistView::BlockHeight(size_t block) const {
	const int gap = m_groups.IsLastBlockOfAlbum(block) ? 0 : Scaled(kBlockGap);
	return (std::max)(BlockRowsHeight(block), BlockMinimumHeight(block)) + gap;
}

// Tall enough for the cover and the info lines. A block known to have no album art needs only its info lines, and so
// does every block of a preset that shows text alone.
int PlaylistView::BlockMinimumHeight(size_t block) const {
	const int lines = m_blockLineCount * GetItemHeight();
	if (!ShowsCovers()) return lines;
	if (m_settings.collapseMissingArt && block < m_blockWithoutArt.size() && m_blockWithoutArt[block]) return lines;
	return (std::max)(Scaled(CoverColumnWidth(CoverSize())), lines);
}

// A row grows upward to hold subgroup labels, and the last row of a block grows downward
// to reach the height of the cover and to leave the gap before the next block.
int PlaylistView::GetItemHeight2(size_t item) const {
	if (!ShowsGroups() || item >= m_groups.ItemCount()) return -1;
	const int rowHeight = GetItemHeight();
	int height = (LabelLinesAbove(item) + 1) * rowHeight;
	const size_t block = m_groups.BlockIndexOf(item);
	const bool lastInBlock = item + 1 == m_groups.BlockItems(block).second;
	if (lastInBlock) height += BlockHeight(block) - BlockRowsHeight(block);
	// A block's last row always reports its height, even a plain one. Its height changes with the cover size, and the
	// list keeps an updated height of -1 instead of dropping it (ReloadItems), which would break the row offsets.
	return lastInBlock || height > rowHeight ? height : -1;
}

// The labels belong to the row's clickable area. The space below a block's last row does not.
int PlaylistView::GetItemHeight2Content(size_t item, int) const {
	return (LabelLinesAbove(item) + 1) * GetItemHeight();
}

void PlaylistView::RenderItem(t_size item, const CRect& itemRect, const CRect& updateRect, CDCHandle dc) {
	const int labelHeight = item < m_groups.ItemCount() ? LabelLinesAbove(item) * GetItemHeight() : 0;
	if (labelHeight == 0) {
		RenderTrackRow(item, itemRect, updateRect, dc);
		return;
	}
	CRect labelRect = itemRect;
	labelRect.bottom = labelRect.top + labelHeight;
	RenderSubgroupLabels(item, labelRect, dc);

	CRect rowRect = itemRect;
	rowRect.top = labelRect.bottom;
	RenderTrackRow(item, rowRect, updateRect, dc);
}

// As the list control draws a row, except for the selection. The list control draws a selected row in the style of
// Windows' own lists, which frames every row and so puts a dark line between selected rows. Here a selected row is
// filled flat with a pale tint, so a run of selected tracks reads as one block.
void PlaylistView::RenderTrackRow(t_size item, const CRect& rowRect, const CRect& updateRect, CDCHandle dc) {
	const bool weHaveFocus = ::GetFocus() == m_hWnd;
	if (IsPlayingItem(item)) m_playingRowDrawn = item;
	const COLORREF fill = IsItemSelected(item) ? SelectionFill(weHaveFocus) : GetSysColorHook(colorBackground);
	CRect selectionRect = rowRect;
	AdjustSelectionRect(item, selectionRect);
	RenderItemBackground(dc, selectionRect, item, fill);
	{
		DCStateScope state(dc);
		dc.SetBkMode(TRANSPARENT);
		dc.SetBkColor(fill);
		dc.SetTextColor(GetSysColorHook(colorText));
		RenderItemText(item, rowRect, updateRect, dc, true);
	}
	if (weHaveFocus && IsItemFocused(item)) PaintUtils::FocusRect2(dc, selectionRect, fill);
}

COLORREF PlaylistView::HeaderTextColor() const {
	return m_settings.customHeaderColor ? m_settings.headerColor : GetSysColorHook(colorHighlight);
}

COLORREF PlaylistView::LabelTextColor() const {
	return m_settings.customLabelColor ? m_settings.labelColor : GetSysColorHook(colorHighlight);
}

COLORREF PlaylistView::StarFillColor() const {
	return m_settings.customStarColor ? m_settings.starColor : GetSysColorHook(colorHighlight);
}

// A tint of the selection colour (the Default UI colour, or Windows' accent) over the background. The tint is
// stronger on a dark background, where a pale one would hardly show, and weaker while the panel has no focus.
COLORREF PlaylistView::SelectionFill(bool focused) const {
	const int percent = GetDarkMode() ? (focused ? 45 : 30) : (focused ? 22 : 13);
	return PaintUtils::BlendColor(GetSysColorHook(colorBackground), GetSysColorHook(colorSelection), percent);
}

// Labels sit over the track columns. The outermost subgroup level gets a rule to its right.
void PlaylistView::RenderSubgroupLabels(size_t item, const CRect& labelRect, CDCHandle dc) {
	const std::span<const GroupModel::LabelLine> lines = m_groups.LabelLinesOf(item);
	if (lines.empty()) return;
	DCStateScope state(dc);
	dc.FillSolidRect(labelRect, GetSysColorHook(colorBackground));
	SelectObjectScope fontScope(dc, static_cast<HGDIOBJ>(GetFont()));
	dc.SetTextColor(LabelTextColor());
	dc.SetBkMode(TRANSPARENT);

	const int rowHeight = GetItemHeight();
	const int padding = static_cast<int>(GetColumnSpacing());
	// The labels go over the widest run of track columns side by side, clear of the cover and info columns wherever
	// the user put them. With those at one end, that is all the track columns.
	const std::vector<int> order = GetColumnOrderArray();
	std::vector<int> widths;
	for (const int column : order) widths.push_back(static_cast<int>(GetSubItemWidth(static_cast<size_t>(column))));
	const std::optional<std::pair<size_t, size_t>> run = WidestTrackRun(order, widths);
	if (!run) return;
	const int left = GetSubItemRect(item, static_cast<size_t>(order[run->first])).left;
	const int right = GetSubItemRect(item, static_cast<size_t>(order[run->second])).right;
	CRect lineRect(left + padding, labelRect.top, right - padding, labelRect.top + rowHeight);
	for (const GroupModel::LabelLine& line : lines) {
		const size_t level = line.level;
		const char* const text = line.text.c_str();
		// The section's right end sits as the album's does on the header (UpdateGroupTexts). The label and its rule stop
		// before it. The right end stays in sight when the columns run past the window.
		CRect textRect = lineRect;
		const std::string summary = WithoutColorMarks(line.end);
		pfc::stringcvt::string_os_from_utf8 wide(WithoutColorMarks(line.text).c_str());
		const int textWidth = m_text.Width(dc, View(wide));
		const HeaderLineSpans spans = SplitLine(dc, summary, textWidth, textRect);
		const CRect summaryRect(spans.summary.left, textRect.top, spans.summary.right, textRect.bottom);
		if (summaryRect.Width() > 0) m_text.Draw(dc, View(pfc::stringcvt::string_os_from_utf8(summary.c_str())), summaryRect, TextPainter::Align::Right, spans.summaryCut);

		RenderLeftText(text, textRect, dc);
		const int ruleGap = rowHeight / 2;
		if (level == 0 && textWidth + ruleGap < textRect.Width()) {
			const int y = textRect.CenterPoint().y;
			const COLORREF ruleColor = PaintUtils::BlendColor(LabelTextColor(), GetSysColorHook(colorBackground), 25);
			PaintUtils::DrawSmoothedLine(dc, CPoint(textRect.left + textWidth + ruleGap, y), CPoint(textRect.right, y), ruleColor, 1.0 * m_dpi.cy / 96.0);
		}
		lineRect.OffsetRect(0, rowHeight);
	}
}

void PlaylistView::RenderGroupOverlayColumn(size_t baseItem, size_t subItem, const CRect& albumColumnRect, const CRect& updateRect, CDCHandle dc) {
	if (subItem >= kFirstTrackColumn || baseItem >= m_groups.ItemCount()) return;

	const size_t album = m_groups.AlbumIndexOf(baseItem);
	int top = albumColumnRect.top;
	for (size_t block = m_groups.AlbumAt(album).firstBlock; block < m_groups.AlbumBlockEnd(album); ++block) {
		const CRect blockRect(albumColumnRect.left, top, albumColumnRect.right, top + BlockHeight(block));
		top = blockRect.bottom;
		if (blockRect.bottom <= updateRect.top) continue;
		if (blockRect.top >= updateRect.bottom) break;

		dc.FillSolidRect(blockRect, GetSysColorHook(colorBackground));
		const CRect contentRect = CoverBlockContentRect(block, blockRect);
		if (subItem == kCoverColumn) {
			// Drawing a cover reads it, which a hidden cover column has no use for.
			if (ShowsCovers()) RenderCover(block, contentRect, dc);
		} else {
			RenderInfoLines(block, contentRect, dc);
		}
	}
}

// The group at the top of the view, when its own header has scrolled out above.
std::optional<PlaylistView::PinnedHeader> PlaylistView::FindPinnedHeader(int rowsLower) const {
	const size_t count = m_groups.ItemCount();
	if (!m_settings.pinHeaders || count == 0 || GetItemCount() != count) return std::nullopt;
	CRect visible = GetVisibleRectAbs();
	visible.OffsetRect(0, -rowsLower);
	const size_t album = m_groups.AlbumIndexOf((std::min)(IndexFromPointAbs(visible.top), count - 1));
	const size_t first = m_groups.AlbumAt(album).firstItem;
	CRect header;
	if (!GetGroupHeaderRectAbs2(first, header) || header.top >= visible.top) return std::nullopt;
	int bottom = visible.top + header.Height();
	CRect nextHeader;
	if (album + 1 < m_groups.AlbumCount() && GetGroupHeaderRectAbs2(m_groups.AlbumAt(album + 1).firstItem, nextHeader)) {
		bottom = (std::min)(bottom, static_cast<int>(nextHeader.top));
	}
	if (bottom <= visible.top) return std::nullopt;
	CRect pinned = RectAbsToClient(CRect(header.left, bottom - header.Height(), header.right, bottom));
	pinned.OffsetRect(0, rowsLower);
	return PinnedHeader{ first, pinned };
}

// Drawn over the rows after them, as the list control draws its drop marks.
void PlaylistView::RenderOverlay2(const CRect& updateRect, CDCHandle dc) {
	if (const std::optional<PinnedHeader> pinned = FindPinnedHeader()) {
		const CRect client = GetClientRectHook();
		CRect band(client.left, (std::max)(pinned->rect.top, client.top), client.right, pinned->rect.bottom);
		CRect area;
		if (area.IntersectRect(band, updateRect)) {
			DCStateScope state(dc);
			dc.IntersectClipRect(band);
			dc.FillSolidRect(band, GetSysColorHook(colorBackground));
			RenderGroupHeader2(pinned->firstItem, pinned->rect, area, dc);
			// A faint line under the band shows that rows pass beneath it: the background with a little of the text colour.
			const COLORREF line = PaintUtils::BlendColor(GetSysColorHook(colorBackground), GetSysColorHook(colorText), 15);
			dc.FillSolidRect(CRect(band.left, band.bottom - 1, band.right, band.bottom), line);
		}
	}
	// The drop line goes where DropAt puts it (m_drop is the answer behind the mark): the list control's own is clipped
	// away and drawn there instead.
	const size_t mark = GetDropMark();
	const bool line = mark != SIZE_MAX && mark == m_drop.index;
	const std::optional<int> lineAbs = line ? std::optional<int>(DropLineAbs(m_drop)) : std::nullopt;
	if (lineAbs != m_dropLineDrawnAbs) {
		// The list control repaints only around its own line when the place changes or the drag ends.
		if (m_dropLineDrawnAbs) InvalidateRect(DropMarkerRect(*m_dropLineDrawnAbs - GetViewOffset().y));
		if (lineAbs) InvalidateRect(DropMarkerRect(*lineAbs - GetViewOffset().y));
		m_dropLineDrawnAbs = lineAbs;
	}
	{
		DCStateScope state(dc);
		if (line) dc.ExcludeClipRect(DropMarkerUpdateRect(mark, false));
		__super::RenderOverlay2(updateRect, dc);
	}
	if (lineAbs) RenderDropMarkerByOffset2(*lineAbs - GetViewOffset().y, dc);
}

// Draws the text part by part. Bracketed parts, as in "Song (Remastered 2012)", take a colour halfway to the background.
// foobar2000's < > marks take the text a step towards the background or towards the highlight colour, as the Default UI
// playlist does. Text that does not fit starts at the left and ends in an ellipsis.
void PlaylistView::RenderTextParts(const char* text, const CRect& textRect, TextPainter::Align align, bool dimBrackets, CDCHandle dc) {
	const bool marks = HasColorMarks(text);
	if (!marks && !(dimBrackets && HasBracket(text))) {
		const pfc::stringcvt::string_os_from_utf8 wide(text);
		m_text.Draw(dc, View(wide), textRect, align, true);
		return;
	}
	DCStateScope state(dc);
	dc.SetBkMode(TRANSPARENT);
	const COLORREF plain = dc.GetTextColor();
	const COLORREF background = GetSysColorHook(colorBackground);
	// Header and label text is in the highlight colour already, so there the bright steps go towards the track text colour.
	const COLORREF highlight = plain == GetSysColorHook(colorHighlight) ? GetSysColorHook(colorText) : GetSysColorHook(colorHighlight);
	struct Drawn {
		std::wstring text;
		COLORREF color;
		int width;
	};
	std::vector<Drawn> parts;
	int total = 0;
	for (const TextPart& part : SplitTextParts(text, dimBrackets)) {
		// Steps measured on the Default UI's playlist in 2.26: about a fifth of the way to the background per dim step;
		// the brightest step is the highlight colour.
		COLORREF color = plain;
		if (part.shade < 0) color = PaintUtils::BlendColor(plain, background, -22 * part.shade);
		if (part.shade > 0) color = PaintUtils::BlendColor(plain, highlight, 100 * part.shade / kMarkSteps);
		if (part.dim) color = PaintUtils::BlendColor(color, background, 50);
		std::wstring wide = pfc::stringcvt::string_os_from_utf8(part.text.c_str()).get_ptr();
		const int width = m_text.Width(dc, wide);
		total += width;
		parts.push_back({ std::move(wide), color, width });
	}
	int x = textRect.left;
	if (total <= textRect.Width()) {
		if (align == TextPainter::Align::Right) x = textRect.right - total;
		if (align == TextPainter::Align::Center) x = textRect.left + (textRect.Width() - total) / 2;
	}
	for (const Drawn& part : parts) {
		if (x >= textRect.right) break;
		CRect partRect(x, textRect.top, textRect.right, textRect.bottom);
		const bool fits = x + part.width <= textRect.right;
		dc.SetTextColor(part.color);
		m_text.Draw(dc, part.text, partRect, TextPainter::Align::Left, !fits);
		if (!fits) break;
		x += part.width;
	}
}

// Header and label text, with bracketed parts dimmed as in the track cells when that setting is on.
void PlaylistView::RenderLeftText(const char* text, const CRect& textRect, CDCHandle dc) {
	RenderTextParts(text, textRect, TextPainter::Align::Left, m_settings.dimBrackets, dc);
}

void PlaylistView::RenderSubItemText(t_size item, t_size subItem, const CRect& subItemRect, const CRect& updateRect, CDCHandle dc, bool allowColors) {
	if (IsLikeColumn(subItem)) {
		RenderLikeCell(item, subItem, subItemRect, dc);
		return;
	}
	if (!IsRatingColumn(subItem)) {
		// The playing track is drawn in bold, so it stands out even when the Playing column is hidden.
		// The list control selects its own font for each row, so the bold font goes in here, per cell.
		const bool bold = m_settings.boldPlaying && m_playingFont && IsPlayingItem(item);
		SelectObjectScope fontScope(dc, bold ? static_cast<HGDIOBJ>(static_cast<HFONT>(m_playingFont)) : static_cast<HGDIOBJ>(dc.GetCurrentFont()));
		// The pause sign (U+23F8) is drawn as two bars in the text colour: the font's ⏸ blurs the gap between its bars at
		// this size.
		pfc::string8 text;
		if (FormatCellText(item, subItem, text) && strcmp(text.c_str(), "⏸") == 0) {
			const int barHeight = GetItemHeight() / 2;
			const int barWidth = (std::max)(2, barHeight / 4);
			const int gap = barWidth;
			const int top = subItemRect.top + (GetItemHeight() - barHeight) / 2;
			const int left = subItemRect.left + (subItemRect.Width() - (2 * barWidth + gap)) / 2;
			dc.FillSolidRect(CRect(left, top, left + barWidth, top + barHeight), dc.GetTextColor());
			dc.FillSolidRect(CRect(left + barWidth + gap, top, left + 2 * barWidth + gap, top + barHeight), dc.GetTextColor());
			return;
		}
		// Every track cell is a plain text cell (GetCellType is not overridden), drawn here as the list control would,
		// so its text goes through the same painter as the rest of the panel. Brackets are dimmed in left-aligned cells only.
		const bool leftAligned = (GetColumnFormat(subItem) & HDF_JUSTIFYMASK) == HDF_LEFT;
		RenderTextParts(text.c_str(), GetItemTextRectHook(item, subItem, subItemRect), AlignOfColumnFormat(GetColumnFormat(subItem)), m_settings.dimBrackets && leftAligned, dc);
		return;
	}
	const int savedRating = RatingOf(item, subItem);
	const int rating = m_starHover.ShownRating(item, subItem, savedRating);
	const int slot = StarSlotWidth();
	UpdateStarFont();
	DCStateScope state(dc);
	if (m_starFontIsIcons) dc.SelectFont(m_starFont);
	dc.SetBkMode(TRANSPARENT);
	dc.IntersectClipRect(subItemRect);
	const int left = subItemRect.left + RatingGapWidth(slot, static_cast<int>(GetColumnSpacing()));
	CRect starRect(left, subItemRect.top, left + slot, subItemRect.top + GetItemHeight());
	// Filled stars take the star colour and empty ones fade toward the background, so a rating reads at a glance.
	// While the pointer previews a rating the filled stars are paler, as in the Windows rating control,
	// so the preview does not look saved until the click.
	const COLORREF background = GetSysColorHook(colorBackground);
	const COLORREF filled = rating != savedRating ? PaintUtils::BlendColor(StarFillColor(), background, 45) : StarFillColor();
	const COLORREF empty = PaintUtils::BlendColor(dc.GetTextColor(), background, 55);
	const wchar_t* const filledGlyph = m_starFontIsIcons ? L"\xE735" : L"\x2605";
	const wchar_t* const emptyGlyph = m_starFontIsIcons ? L"\xE734" : L"\x2606";
	for (int star = 1; star <= kMaxRating; ++star) {
		dc.SetTextColor(star <= rating ? filled : empty);
		DrawScaled(dc, starRect, PopScaleOf(item, subItem, star), [&] {
			dc.DrawText(star <= rating ? filledGlyph : emptyGlyph, 1, starRect, DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_CENTER);
		});
		starRect.OffsetRect(slot, 0);
	}
}
