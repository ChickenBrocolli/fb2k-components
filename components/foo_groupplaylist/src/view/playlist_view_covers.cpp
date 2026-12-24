#include "stdafx.h"

#include "view/playlist_view_internal.h"
#include "view/block_key_hook.h"

PanelPart PlaylistView::PartAt(CPoint clientPoint) const {
	return ::PartAt(LayoutAt(clientPoint));
}

// The layout around the point as the list control has it, for PartAt (panel_parts.h), which decides.
// The cover and info columns of a block reach below its track rows: the last row is made taller to fit the cover. The
// list control does not count that extra space as part of any row, so the row is found from the full row heights here.
// Otherwise a block with one track could hardly be clicked at all.
PartLayout PlaylistView::LayoutAt(CPoint clientPoint) const {
	PartLayout at;
	at.x = clientPoint.x;
	at.y = clientPoint.y;
	at.top = GetClientRectHook().top;
	if (const std::optional<PinnedHeader> pinned = FindPinnedHeader()) at.pinned = PartLayout::Pinned{ pinned->firstItem, pinned->rect.bottom };
	size_t header = 0;
	if (GroupHeaderFromPoint2(clientPoint, header)) at.groupHeader = header;
	const size_t count = GetItemCount();
	const size_t item = count > 0 && count == m_groups.ItemCount() ? IndexFromPointAbs(PointClientToAbs(clientPoint).y) : SIZE_MAX;
	if (item < count) {
		const int top = GetItemRect(item).top;
		at.row = PartLayout::Row{ item, top, top + GetItemHeightCached(item), GetItemHeight(), m_groups.LabelLinesOf(item) };
		const auto spanOf = [&](size_t column) {
			const CRect cell = GetSubItemRect(item, column);
			return PartSpan{ cell.left, cell.right };
		};
		for (const int column : GetColumnOrderArray()) {
			const PartSpan span = spanOf(static_cast<size_t>(column));
			if (span.right > span.left) at.columns.push_back({ static_cast<size_t>(column), span });
		}
		at.cover = spanOf(kCoverColumn);
		if (m_blockLineCount > 0) at.info = spanOf(kInfoColumn);
		// Only the picture is the cover. The cover column below it, or where a block has no cover, is empty space.
		if (at.cover.Holds(at.x)) {
			if (const std::optional<CRect> picture = CoverPictureRectOf(m_groups.BlockIndexOf(item))) at.coverPicture = PartRect{ picture->left, picture->top, picture->right, picture->bottom };
		}
	}
	return at;
}

size_t PlaylistView::BlockOf(const PanelPart& part) const {
	return part.item < m_groups.ItemCount() ? m_groups.BlockIndexOf(part.item) : SIZE_MAX;
}

std::optional<CRect> PlaylistView::CoverPictureRectOf(size_t block) const {
	const size_t first = m_groups.BlockAt(block).firstItem;
	metadb_handle_ptr track;
	if (!m_playlists->activeplaylist_get_item_handle(track, first)) return std::nullopt;
	const int loadedPixels = Scaled(m_settings.coverSize);
	const std::optional<SIZE> picture = m_covers.PictureSize(track, loadedPixels);
	if (!picture) return std::nullopt;
	const CRect cell = GetSubItemRect(first, kCoverColumn);
	const int top = GetItemRect(first).top;
	const CRect blockRect(cell.left, top, cell.right, top + BlockHeight(block));
	const int size = Scaled(CoverSize());
	return CoverPictureRect(CoverBlockContentRect(block, blockRect), MulDiv(picture->cx, size, loadedPixels), MulDiv(picture->cy, size, loadedPixels));
}

// A cover that is not square sits in the middle of its square.
CRect PlaylistView::CoverPictureRect(const CRect& contentRect, int width, int height) const {
	const int inset = Scaled(kCoverInset);
	const int size = Scaled(CoverSize());
	const int left = contentRect.left + inset + (size - width) / 2;
	const int top = contentRect.top + inset + (size - height) / 2;
	return CRect(left, top, left + width, top + height);
}

// Selects the tracks of a cover block and puts the focus on its first track, which it returns.
size_t PlaylistView::SelectCoverBlock(size_t block) {
	const size_t first = m_groups.BlockAt(block).firstItem;
	SetSelection(pfc::bit_array_true(), pfc::bit_array_range(first, m_groups.BlockSize(block)));
	SetFocusItem(first);
	return first;
}

// With Ctrl, a click on a label row or a cover takes its tracks into the selection or out of it; with Shift it
// adds them. An album header does the same in the list control. False without either key.
bool PlaylistView::SelectPartWithModifiers(WPARAM keys, size_t first, size_t count) {
	if ((keys & (MK_CONTROL | MK_SHIFT)) == 0 || count == 0) return false;
	const pfc::bit_array_range range(first, count);
	if ((keys & MK_CONTROL) != 0) SetSelection(range, pfc::bit_array_val(GetSelectedCount(range, 1) == 0));
	else SetSelection(range, pfc::bit_array_true());
	SetFocusItem(first);
	return true;
}

// A press on a cover selects the tracks under that cover, and a drag from there moves them (OnCoverMouseMove).
// The list control cannot start that drag: much of a cover lies below its track rows, where it sees no row.
// A selection that already holds the cover's tracks stays for the drag, so several covers move together.
LRESULT PlaylistView::OnCoverButtonDown(UINT, WPARAM keys, LPARAM position, BOOL& handled) {
	const CPoint point(position);
	const PanelPart part = PartAt(point);
	if (part.kind == PanelPartKind::CoverColumn) {
		// Empty space: a click clears the selection. Left to the list control, a press beside a track row would select
		// that track.
		SetFocus();
		if ((keys & (MK_CONTROL | MK_SHIFT)) == 0) SetSelection(pfc::bit_array_true(), pfc::bit_array_false());
		return 0;
	}
	if (part.kind != PanelPartKind::CoverPicture) {
		handled = FALSE;
		return 0;
	}
	SetFocus();
	const size_t block = BlockOf(part);
	const size_t first = m_groups.BlockAt(block).firstItem;
	const size_t count = m_groups.BlockSize(block);
	if (SelectPartWithModifiers(keys, first, count)) return 0;
	SelectForMenu(first, count);
	SetFocusItem(first);
	m_coverPress = CoverPress{ point, first, count };
	SetCapture();
	return 0;
}

// Released without a drag: a click, which leaves only this cover's tracks selected.
LRESULT PlaylistView::OnCoverButtonUp(UINT, WPARAM, LPARAM, BOOL& handled) {
	handled = FALSE;
	if (!m_coverPress) return 0;
	const CoverPress press = *m_coverPress;
	m_coverPress.reset();
	if (GetCapture() == m_hWnd) ReleaseCapture();
	if (press.first + press.count <= GetItemCount()) SetSelection(pfc::bit_array_true(), pfc::bit_array_range(press.first, press.count));
	return 0;
}

// A double click on a cover plays the tracks under that cover from the first one.
LRESULT PlaylistView::OnCoverDoubleClick(UINT, WPARAM, LPARAM position, BOOL& handled) {
	const PanelPart part = PartAt(CPoint(position));
	if (part.kind != PanelPartKind::CoverPicture) {
		// Empty space in the cover column plays nothing, and the list control would play the track row beside it.
		handled = part.kind == PanelPartKind::CoverColumn ? TRUE : FALSE;
		return 0;
	}
	// The cover's tracks are selected first, as a double click on an album header selects the album.
	m_playlists->activeplaylist_execute_default_action(SelectCoverBlock(BlockOf(part)));
	return 0;
}

LRESULT PlaylistView::OnCoverMouseMove(UINT, WPARAM buttons, LPARAM position, BOOL& handled) {
	handled = FALSE;
	if (!m_coverPress) return 0;
	if ((buttons & MK_LBUTTON) == 0) {
		m_coverPress.reset();
		return 0;
	}
	const CPoint point(position);
	const CPoint origin = m_coverPress->point;
	if (std::abs(point.x - origin.x) <= GetSystemMetrics(SM_CXDRAG) && std::abs(point.y - origin.y) <= GetSystemMetrics(SM_CYDRAG)) return 0;
	m_coverPress.reset();
	if (GetCapture() == m_hWnd) ReleaseCapture();
	RunDragDrop(PointClientToAbs(origin), false);
	handled = TRUE;
	return 0;
}

// Which blocks have no album art, as far as the covers read so far tell, for collapseMissingArt. True when that changed.
// What was learned is kept by file: the cache drops covers that were not drawn for a while, and F5 drops them all, and a
// block would grow and shrink again each time.
bool PlaylistView::UpdateBlocksWithoutArt() {
	const size_t count = ShowsCovers() && m_settings.collapseMissingArt ? m_groups.BlockCount() : 0;
	std::vector<bool> without(count, false);
	const int pixels = Scaled(m_settings.coverSize);
	metadb_handle_ptr track;
	for (size_t block = 0; block < count; ++block) {
		if (!m_playlists->activeplaylist_get_item_handle(track, m_groups.BlockAt(block).firstItem)) continue;
		const std::string path = track->get_path();
		if (m_covers.KnowsPicture(track, pixels)) m_withoutArtByPath[path] = !m_covers.PictureSize(track, pixels);
		const auto learned = m_withoutArtByPath.find(path);
		without[block] = learned != m_withoutArtByPath.end() && learned->second;
	}
	if (without == m_blockWithoutArt) return false;
	m_blockWithoutArt = std::move(without);
	return true;
}

// Covers load in the background, so a block learns that it has no album art after it was laid out.
LRESULT PlaylistView::OnCoverLoadsFinished(UINT, WPARAM, LPARAM, BOOL&) {
	m_coverLoadsPosted = false;
	if (UpdateBlocksWithoutArt()) ResizeBlocks(CurrentTopRow());
	return 0;
}

// For a cover that changed on disk, or one that failed to load.
void PlaylistView::ReloadCover(size_t block) {
	metadb_handle_ptr track;
	if (block >= m_groups.BlockCount() || !m_playlists->activeplaylist_get_item_handle(track, m_groups.BlockAt(block).firstItem)) return;
	m_covers.Forget(track);
	Invalidate();
}

void PlaylistView::ReloadAllCovers() {
	m_covers.Clear();
	Invalidate();
}

// Opens the folder of the block's first track in Explorer, with that file selected.
void PlaylistView::OpenCoverFolder(size_t block) {
	metadb_handle_ptr track;
	if (block >= m_groups.BlockCount() || !m_playlists->activeplaylist_get_item_handle(track, m_groups.BlockAt(block).firstItem)) return;
	pfc::string8 path;
	filesystem::g_get_display_path(track->get_path(), path);
	const std::wstring arguments = L"/select,\"" + std::wstring(pfc::stringcvt::string_os_from_utf8(path).get_ptr()) + L"\"";
	ShellExecuteW(m_hWnd, L"open", L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL);
}

// Where the cover and its text go inside the block. With pinned headers they stay in view below the
// pinned header while the block's tracks scroll, until the end of the block pushes them up.
CRect PlaylistView::CoverBlockContentRect(size_t block, const CRect& blockRect) const {
	if (!m_settings.pinHeaders) return blockRect;
	const int gap = m_groups.IsLastBlockOfAlbum(block) ? 0 : Scaled(kBlockGap);
	const int height = (std::min)(BlockMinimumHeight(block), blockRect.Height() - gap);
	const int lowest = static_cast<int>(blockRect.bottom) - gap - height;
	const int wanted = GetClientRectHook().top + GetGroupHeaderHeight();
	const int top = (std::max)(static_cast<int>(blockRect.top), (std::min)(wanted, lowest));
	return CRect(blockRect.left, top, blockRect.right, top + height);
}

// The caller clips drawing to the column, so a cover wider than the column is cut off, not squeezed.
// During a drag of the cover column the covers of the saved size are stretched to the dragged size, so no file is read
// again for each new width. After the drag, a cover still loading at the new size is stretched from its old size.
void PlaylistView::RenderCover(size_t block, const CRect& blockRect, CDCHandle dc) {
	const int size = Scaled(CoverSize());
	metadb_handle_ptr track;
	if (!m_playlists->activeplaylist_get_item_handle(track, m_groups.BlockAt(block).firstItem)) return;
	m_covers.DrawCover(track, Scaled(m_settings.coverSize), [&](HBITMAP cover, int madeForPixels, double arrivedMs) {
		BITMAP dimensions = {};
		if (!GetObject(cover, sizeof(dimensions), &dimensions) || madeForPixels <= 0) return;
		CDC memory;
		memory.CreateCompatibleDC(dc);
		SelectObjectScope bitmapScope(memory, cover);
		const int width = MulDiv(dimensions.bmWidth, size, madeForPixels);
		const int height = MulDiv(dimensions.bmHeight, size, madeForPixels);
		const CRect picture = CoverPictureRect(blockRect, width, height);
		// A cover that just arrived fades in; the effect clock draws its place again until it is fully there.
		const int opacity = FadeInOpacity(arrivedMs, NowMs(), kCoverFadeMs);
		if (opacity < 255) {
			m_fadingCovers.Note({ picture.left, picture.top, picture.right, picture.bottom });
			StartEffectClock();
		}
		// The cover keeps its transparency, so a cover with a see-through background sits on the row colour.
		const BLENDFUNCTION blend = { AC_SRC_OVER, 0, static_cast<BYTE>(opacity), AC_SRC_ALPHA };
		dc.AlphaBlend(picture.left, picture.top, width, height, memory, 0, 0, dimensions.bmWidth, dimensions.bmHeight, blend);
	});
}

// The value of each line beside each cover, and within each group the lines like those of the cover above, dimmed.
void PlaylistView::UpdateCoverLineValues() {
	m_coverLineValues.assign(m_groups.BlockCount(), {});
	m_coverLineLooks.assign(m_groups.BlockCount(), {});
	if (!ShowsGroups() || m_coverLines.lines.empty()) {
		KeepCoverLineFlow();
		return;
	}
	ReadMissingGroupValues();
	std::pair<size_t, std::vector<std::string>> coverText(SIZE_MAX, std::vector<std::string>());
	for (size_t block = 0; block < m_groups.BlockCount(); ++block) {
		const auto [first, end] = m_groups.BlockItems(block);
		const GroupValues values = m_groupSums.Of(first, end);
		for (size_t line = 0; line < m_coverLines.lines.size(); ++line) {
			m_coverLineValues[block].push_back(CoverLineValue(m_coverLines.lines[line], m_coverValuePlans[line], m_coverPieceScripts[line],
				m_coverLineScripts[line], first, end, values, coverText));
		}
	}
	for (size_t album = 0; album < m_groups.AlbumCount(); ++album) {
		const size_t first = m_groups.AlbumAt(album).firstBlock;
		const size_t end = m_groups.AlbumBlockEnd(album);
		std::vector<std::vector<CoverLineLook>> looks = CoverLineLooks({ m_coverLineValues.begin() + static_cast<std::ptrdiff_t>(first), m_coverLineValues.begin() + static_cast<std::ptrdiff_t>(end) });
		for (size_t block = first; block < end; ++block) m_coverLineLooks[block] = std::move(looks[block - first]);
	}
	KeepCoverLineFlow();
}

std::string PlaylistView::CoverLineValue(const CoverLine& line, const LineValuePlan& plan, const std::vector<titleformat_object::ptr>& pieceScripts,
                                         const titleformat_object::ptr& lineScript, size_t first, size_t end, const GroupValues& values,
                                         std::pair<size_t, std::vector<std::string>>& coverText, bool everyText) const {
	GroupValueHook hook(&values);
	pfc::string8_fastalloc text;
	// A piece can be colour marks alone, which count only in the line they mark (FormatShown).
	std::string value = LineValueOf(plan, first, end,
		[&](size_t piece, size_t item) {
			m_playlists->activeplaylist_item_format_title(item, &hook, text, pieceScripts[piece], nullptr, playback_control::display_level_none);
			return std::string(text.c_str());
		},
		[&](size_t item) {
			return CoverLineText(line,
				[&] {
					FormatShown(item, lineScript, text, &hook);
					return std::string(text.c_str());
				},
				[&]() -> const std::vector<std::string>& {
					if (coverText.first != item) {
						m_playlists->activeplaylist_item_format_title(item, &hook, text, m_blockScript, nullptr, playback_control::display_level_none);
						coverText = { item, PatternLines(text.c_str(), m_coverLines.lineBreak) };
					}
					return coverText.second;
				});
		}, everyText);
	if (HasColorMarks(value.c_str()) && WithoutColorMarks(value.c_str()).empty()) value.clear();
	return value;
}

// Each line on its row, a line's name in a paler colour and the values lined up after the longest name. A line that
// gives nothing for this cover keeps its row or leaves it to the lines below (CoverLine::takesRow).
std::vector<PlaylistView::CoverLineRow> PlaylistView::CoverLineRows(size_t block, const CRect& contentRect, CDCHandle dc) const {
	std::vector<CoverLineRow> rows;
	if (block >= m_coverLineValues.size()) return rows;
	const std::vector<std::string>& values = m_coverLineValues[block];
	const std::vector<CoverLineLook>& looks = m_coverLineLooks[block];
	int labelWidth = 0;
	for (size_t line = 0; line < values.size() && line < m_coverLines.lines.size(); ++line) {
		if (!m_coverLines.lines[line].takesRow && WithoutColorMarks(values[line]).empty()) continue;
		rows.push_back({ line, CRect(), CRect(), LookOfLine(looks, line) == CoverLineLook::Dimmed });
		if (!m_coverLineLabels[line].empty()) labelWidth = (std::max)(labelWidth, m_text.Width(dc, m_coverLineLabels[line]));
	}
	const int rowHeight = GetItemHeight();
	const int padding = static_cast<int>(GetColumnSpacing());
	const int valueOffset = labelWidth > 0 ? labelWidth + 2 * padding : 0;
	CRect lineRect(contentRect.left + padding, contentRect.top, contentRect.right - padding, contentRect.top + rowHeight);
	for (size_t row = 0; row < rows.size(); ++row) {
		if (lineRect.top >= contentRect.bottom) {
			rows.resize(row);
			break;
		}
		rows[row].rect = lineRect;
		rows[row].value = lineRect;
		if (!m_coverLineLabels[rows[row].line].empty()) rows[row].value.left += valueOffset;
		lineRect.OffsetRect(0, rowHeight);
	}
	return rows;
}

void PlaylistView::RenderInfoLines(size_t block, const CRect& blockRect, CDCHandle dc) {
	SelectObjectScope fontScope(dc, static_cast<HGDIOBJ>(GetFont()));
	dc.SetBkMode(TRANSPARENT);
	const COLORREF background = GetSysColorHook(colorBackground);
	const COLORREF plainText = GetSysColorHook(colorText);
	const COLORREF plainLabel = PaintUtils::BlendColor(plainText, background, 45);
	for (const CoverLineRow& row : CoverLineRows(block, blockRect, dc)) {
		const COLORREF textColor = row.dimmed ? PaintUtils::BlendColor(plainText, background, kDimmedCoverLinePercent) : plainText;
		const COLORREF labelColor = row.dimmed ? PaintUtils::BlendColor(plainLabel, background, kDimmedCoverLinePercent) : plainLabel;
		const std::wstring& label = m_coverLineLabels[row.line];
		if (!label.empty()) {
			dc.SetTextColor(labelColor);
			m_text.Draw(dc, label, row.rect, TextPainter::Align::Left, true);
		}
		dc.SetTextColor(textColor);
		if (m_coverLineFlow && m_coverLineFlow->whole && m_coverLineFlow->spot == CoverLineSpot{ block, row.line }) RenderFlowingCoverLine(row, dc);
		else RenderTextParts(m_coverLineValues[block][row.line].c_str(), row.value, TextPainter::Align::Left, false, dc);
	}
}

// Ctrl with the mouse wheel resizes the album art of every panel, the same setting as on the Preferences page.
// Without Ctrl the wheel scrolls as usual.
LRESULT PlaylistView::OnCoverWheel(UINT, WPARAM wheel, LPARAM, BOOL& handled) {
	const bool ctrl = (GET_KEYSTATE_WPARAM(wheel) & MK_CONTROL) != 0 || GetKeyState(VK_CONTROL) < 0;
	// A preset that shows the cover text alone has no cover to resize.
	const bool textAlone = ShowsGroups() && !ShowsCovers();
	if (!ctrl || textAlone) {
		handled = FALSE;
		return 0;
	}
	const int notches = GET_WHEEL_DELTA_WPARAM(wheel) / WHEEL_DELTA;
	const int saved = LoadViewSettings().coverSize;
	const int size = ClampCoverSize(saved + notches * 8);
	if (size != saved) ApplyCoverSize(size);
	return 0;
}

// A hidden column has no width, so it sits on the divider of the column to its left, and the header hands a drag
// there to the hidden one. The drag is meant for what the user sees.
bool PlaylistView::IsHiddenColumn(size_t column) const {
	if (column == kCoverColumn) return !ShowsCovers();
	if (column == kInfoColumn) return !ShowsGroups() || m_blockLineCount == 0;
	return false;
}

// Where the hidden info column sits right after the cover, a drag of their shared divider is meant for the cover.
bool PlaylistView::InfoFollowsCover() const {
	const std::vector<int> order = GetColumnOrderArray();
	const auto cover = std::find(order.begin(), order.end(), kCoverOrderColumn);
	return cover != order.end() && cover + 1 != order.end() && *(cover + 1) == kInfoOrderColumn;
}

// A drag of the cover's divider, or of the hidden info column's divider on top of it, sets the cover size.
bool PlaylistView::IsCoverDrag(size_t column) const {
	if (!ShowsCovers()) return false;
	return column == kCoverColumn || (column == kInfoColumn && IsHiddenColumn(kInfoColumn) && InfoFollowsCover());
}

int PlaylistView::CoverSize() const {
	return m_dragCoverSize.value_or(m_settings.coverSize);
}

WidthAt96Dpi PlaylistView::CoverColumnWidthAt96Dpi() const {
	return { static_cast<float>(CoverColumnWidth(CoverSize())) };
}

// The cover column stops at the smallest and the largest cover. While the columns fill the panel, the track columns give
// or take the difference in the same step, so the columns are never wider than the panel. Otherwise the list would show
// a horizontal scroll bar for a moment on every step, and fitting the columns to the panel would hide it again.
void PlaylistView::DragCoverColumn(int width) {
	const int clamped = std::clamp(width, Scaled(CoverColumnWidth(kMinCoverSize)), Scaled(CoverColumnWidth(kMaxCoverSize)));
	if (clamped == static_cast<int>(GetSubItemWidth(kCoverColumn))) return;
	// The header draws once, after every width is set.
	CHeaderCtrl headerCtrl = GetHeaderCtrl();
	headerCtrl.SetRedraw(FALSE);
	{
		pfc::vartoggle_t<bool> fitting(m_fittingColumns, true);
		ResizeColumn(kCoverColumn, static_cast<t_uint32>(clamped), false);
	}
	FitTrackColumns(false);
	headerCtrl.SetRedraw(TRUE);
	headerCtrl.Invalidate();
	const int size = CoverSizeForColumnWidth(WidthAt96DpiOf(clamped));
	if (size != CoverSize()) {
		m_dragCoverSize = size;
		// This lays the view out again, which the new widths need as well.
		ResizeBlocks(CurrentTopRow());
	} else {
		OnColumnsChanged();
	}
	// Windows paints only when no input is waiting, so while the mouse keeps moving the list would not be drawn until
	// the hand slows down. Each step is drawn at once, as libPPUI's own scrolling does (MoveViewOriginNoClip).
	RedrawWindow(nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
}

PlaylistView::TopRow PlaylistView::CurrentTopRow() const {
	const size_t count = GetItemCount();
	if (count == 0) return { 0, 0 };
	const int viewTop = GetViewOrigin().y;
	const size_t row = (std::min)(IndexFromPointAbs(viewTop), count - 1);
	return { row, GetItemOffsetAbs(row) - viewTop };
}

// Where the view starts so that the row is where it was. The row may start below the top of the view, under its
// group header, and may have become shorter than the part of it that was above the view.
int PlaylistView::ViewTopFor(const TopRow& top) const {
	const size_t row = (std::min)(top.row, GetItemCount() - 1);
	const int into = std::clamp(-top.offset, -GetGroupHeaderHeight(), (std::max)(0, GetItemHeightCached(row) - 1));
	return (std::max)(0, GetItemOffsetAbs(row) + into);
}

// Only the blocks' last rows change height with the cover. The rest of the list's layout is kept, unlike ReloadData,
// which forgets every height and would let the view jump and the scroll bar come and go while it lays the rows out again.
// Every last row is measured, so the rows above the view have their true heights, and the row that was at the top of
// the view goes back there.
void PlaylistView::ResizeBlocks(TopRow top) {
	const size_t count = GetItemCount();
	if (!ShowsGroups() || count == 0 || count != m_groups.ItemCount()) {
		OnViewAreaChanged();
		return;
	}
	pfc::bit_array_bittable lastRows(count);
	for (size_t block = 0; block < m_groups.BlockCount(); ++block) {
		lastRows.set(m_groups.BlockItems(block).second - 1, true);
	}
	ReloadItems(lastRows);
	OnViewAreaChanged(CPoint(GetViewOrigin().x, ViewTopFor(top)));
}

// Dragging the cover column's divider sets the cover size. The size is set when the drag ends, because each new size
// reads every cover again.
void PlaylistView::ApplyCoverColumnWidth() {
	const int width = WidthAt96DpiOf(GetSubItemWidth(kCoverColumn));
	const int size = CoverSizeForColumnWidth(width);
	if (size == m_settings.coverSize && width == CoverColumnWidth(size)) return;
	ApplyCoverSize(size);
}
