#include "stdafx.h"

#include "view/playlist_view_internal.h"

namespace {

// A pushed column edge (PushFeel): it holds for this many pixels of the pointer when a column has given all it may,
// and longer at the wall, past which text columns are cut short (96 DPI pixels). Tuned by feel.
constexpr int kColumnFitCatch = 8;
constexpr int kColumnFitWall = 24;

} // namespace

LRESULT PlaylistView::OnHeaderItemChanging(int, LPNMHDR header, BOOL& handled) {
	handled = FALSE;
	const NMHEADER* change = reinterpret_cast<NMHEADER*>(header);
	// Only the user's drag is taken over here: the header holds the mouse while the user drags a divider. The view itself
	// sets these widths too, which also arrives here.
	const bool userDrag = ::GetCapture() == GetHeaderCtrl().m_hWnd;
	const bool widthChange = change->pitem && (change->pitem->mask & HDI_WIDTH);
	if (userDrag && !m_fittingColumns) FinishColumnWidthSlide();
	const size_t column = static_cast<size_t>(change->iItem);
	if (userDrag && !m_fittingColumns && widthChange && IsCoverDrag(column)) {
		handled = TRUE;
		int width = change->pitem->cxy;
		if (column != kCoverColumn) {
			// The cover's right edge follows the pointer, as when its own divider is dragged.
			CHeaderCtrl headerCtrl = GetHeaderCtrl();
			CPoint pointer;
			::GetCursorPos(&pointer);
			headerCtrl.ScreenToClient(&pointer);
			CRect coverRect;
			headerCtrl.GetItemRect(static_cast<int>(kCoverColumn), &coverRect);
			width = pointer.x - coverRect.left;
		}
		DragCoverColumn(width);
		return TRUE;
	}
	if (userDrag && !m_fittingColumns && widthChange && IsHiddenColumn(column)) {
		handled = TRUE;
		return TRUE;
	}
	if (!m_autoSizeColumns || m_fittingColumns || !change->pitem || !(change->pitem->mask & HDI_WIDTH)) return FALSE;
	const std::vector<size_t> onScreen = TrackColumnsOnScreen();
	const auto dragged = std::find(onScreen.begin(), onScreen.end(), static_cast<size_t>(change->iItem));
	if (dragged == onScreen.end()) return FALSE;
	handled = TRUE;
	if (dragged + 1 == onScreen.end()) return TRUE;
	PushTrackColumns(onScreen, static_cast<size_t>(dragged - onScreen.begin()), change->pitem->cxy);
	return TRUE;
}

// A track column's edge pushes the columns beyond it as books along a shelf (PushDivider): each gives down to the width
// its content needs, the nearest first. The widths at the start of the drag and the content widths are taken once, and
// the edge follows the pointer from where the drag started: the header's own width for the dragged column would drift
// when the columns on its left get narrower.
void PlaylistView::PushTrackColumns(const std::vector<size_t>& onScreen, size_t divider, int requestedWidth) {
	CHeaderCtrl headerCtrl = GetHeaderCtrl();
	CPoint pointer;
	::GetCursorPos(&pointer);
	headerCtrl.ScreenToClient(&pointer);
	if (!m_dividerDrag || m_dividerDrag->divider != divider || m_dividerDrag->columns != onScreen) {
		DividerDrag drag;
		drag.columns = onScreen;
		drag.divider = divider;
		// The header asks for the first step already: the drag started that far back.
		drag.startX = pointer.x - (requestedWidth - static_cast<int>(GetSubItemWidth(onScreen[divider])));
		for (const size_t column : onScreen) {
			drag.widths.push_back(static_cast<int>(GetSubItemWidth(column)));
			drag.fits.push_back(ColumnContentWidth(column));
			drag.fixedContent.push_back(IsRatingColumn(column) || IsLikeColumn(column));
			drag.locked.push_back(IsWidthLocked(column));
		}
		m_dividerDrag = std::move(drag);
	}
	const DividerDrag& drag = *m_dividerDrag;
	PushFeel feel;
	feel.minimum = Scaled(kMinFitColumnWidth);
	feel.catchPixels = Scaled(kColumnFitCatch);
	feel.wallPixels = Scaled(kColumnFitWall);
	feel.beyondWall = true;
	ShowTrackWidths(onScreen, PushDivider(drag.widths, drag.fits, drag.fixedContent, drag.divider, pointer.x - drag.startX, feel, drag.locked));
	// Drawn at once, as the cover column drag is: Windows does not paint while the mouse keeps moving.
	RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
}

// Sets the widths of these track columns, one width per column, and draws the header once.
void PlaylistView::ShowTrackWidths(const std::vector<size_t>& onScreen, const std::vector<int>& widths) {
	CHeaderCtrl headerCtrl = GetHeaderCtrl();
	headerCtrl.SetRedraw(FALSE);
	{
		pfc::vartoggle_t<bool> fitting(m_fittingColumns, true);
		for (size_t index = 0; index < onScreen.size() && index < widths.size(); ++index) {
			if (static_cast<int>(GetSubItemWidth(onScreen[index])) != widths[index]) ResizeColumn(onScreen[index], static_cast<t_uint32>(widths[index]), false);
		}
	}
	headerCtrl.SetRedraw(TRUE);
	headerCtrl.Invalidate();
	OnColumnsChanged();
}

// A double-click on a track column's right edge fits the column to its content, as in a spreadsheet: as if the edge
// were dragged to where the content just fits. While the columns fill the panel, a column that needs more takes only
// the room the columns on its right have spare, and cuts no one's text; one that needs less gives the rest to the next
// column. The panel's right edge does not move.
void PlaylistView::FitColumnToContent(size_t column) {
	const int fit = ColumnContentWidth(column);
	const int width = static_cast<int>(GetSubItemWidth(column));
	if (fit == width) return;
	FinishColumnWidthSlide();
	SetFocus();
	ColumnState before = CaptureColumnState();
	if (!m_autoSizeColumns) {
		SlideColumnWidths({ column }, { width }, { fit }, [this, before] {
			CaptureColumnWidths();
			RememberColumnState(before);
		});
		return;
	}
	const std::vector<size_t> onScreen = TrackColumnsOnScreen();
	const auto at = std::find(onScreen.begin(), onScreen.end(), column);
	if (at == onScreen.end() || at + 1 == onScreen.end()) return;
	std::vector<int> widths;
	std::vector<int> fits;
	std::vector<bool> locked;
	for (const size_t walk : onScreen) {
		widths.push_back(static_cast<int>(GetSubItemWidth(walk)));
		fits.push_back(walk == column ? fit : ColumnContentWidth(walk));
		locked.push_back(IsWidthLocked(walk));
	}
	const std::vector<int> fitted = PushDivider(widths, fits, static_cast<size_t>(at - onScreen.begin()), fit - width, Scaled(kMinFitColumnWidth), locked);
	SlideColumnWidths(onScreen, widths, fitted, [this, before] {
		SaveTrackColumnWeights();
		CaptureColumnWidths();
		FitTrackColumns();
		RememberColumnState(before);
	});
}

// The width a cell needs to show all of its content, measured as RenderSubItemText draws it.
int PlaylistView::CellContentWidth(size_t item, size_t column, CDCHandle dc) {
	if (IsLikeColumn(column) || IsRatingColumn(column)) return FixedContentWidth(column);
	const int spacing = static_cast<int>(GetColumnSpacing());
	pfc::string8 text;
	if (!GetSubItemText(item, column, text) || text.is_empty()) return 0;
	const bool bold = m_settings.boldPlaying && m_playingFont && IsPlayingItem(item);
	SelectObjectScope fontScope(dc, bold ? static_cast<HGDIOBJ>(static_cast<HFONT>(m_playingFont)) : static_cast<HGDIOBJ>(GetFont()));
	const pfc::stringcvt::string_os_from_utf8 wide(text.c_str());
	return m_text.Width(dc, View(wide)) + 2 * spacing;
}

// The width that shows the whole heart, or all five stars; it follows the row height. 0 for other columns.
int PlaylistView::FixedContentWidth(ColumnKind kind) const {
	const int spacing = static_cast<int>(GetColumnSpacing());
	const int slot = StarSlotWidth();
	if (kind == ColumnKind::Like) return slot + 2 * spacing;
	if (kind == ColumnKind::Rating) return RatingGapWidth(slot, spacing) + kMaxRating * slot + spacing;
	return 0;
}

int PlaylistView::FixedContentWidth(size_t column) const {
	return column < m_listColumns.size() ? FixedContentWidth(m_listColumns[column].kind) : 0;
}

// While the columns fill the panel, a locked column keeps its width whatever the panel or the other columns do.
// Stars and a heart cut in part would look broken, so their columns always are.
bool PlaylistView::IsWidthLocked(size_t column) const {
	if (IsAlwaysWidthLocked(column)) return true;
	const size_t index = column - kFirstTrackColumn;
	if (column < kFirstTrackColumn || index >= m_layout.columns.size()) return false;
	const ColumnDef* def = FindColumnDef(m_layout.columns[index].name);
	return def && def->widthLocked;
}

std::optional<size_t> PlaylistView::TrackColumnAt(CPoint screenPoint) {
	if (!IsHeaderEnabled()) return std::nullopt;
	CHeaderCtrl headerCtrl = GetHeaderCtrl();
	HDHITTESTINFO hit = {};
	hit.pt = screenPoint;
	headerCtrl.ScreenToClient(&hit.pt);
	const int column = headerCtrl.HitTest(&hit);
	if (column < static_cast<int>(kFirstTrackColumn) || static_cast<size_t>(column) >= kFirstTrackColumn + m_layout.columns.size()) return std::nullopt;
	return static_cast<size_t>(column);
}

// The width of a locked column on screen: its saved one, stars and a heart at least whole. None for the others.
std::optional<int> PlaylistView::LockedWidth(const ColumnLayout::Column& column) const {
	const ColumnDef* def = FindColumnDef(column.name);
	if (!def || !(def->widthLocked || IsClickColumn(def->kind))) return std::nullopt;
	return (std::max)(ScreenWidth(column.width), FixedContentWidth(def->kind));
}

// Locking or unlocking changes no width: every panel and every playlist with columns of its own first keeps the widths
// on screen as its proportions.
void PlaylistView::LockColumnWidth(size_t column, bool lock) {
	if (column < kFirstTrackColumn || column - kFirstTrackColumn >= m_layout.columns.size()) return;
	const std::string name = m_layout.columns[column - kFirstTrackColumn].name;
	std::vector<std::string> names = LoadWidthLockedColumns();
	const auto at = std::find(names.begin(), names.end(), name);
	if (lock == (at != names.end())) return;
	KeepScreenWidthsOfPlaylists();
	for (PlaylistView* view : LiveViews()) view->KeepScreenWidths();
	if (lock) names.push_back(name);
	else names.erase(at);
	SaveWidthLockedColumns(names);
	for (PlaylistView* view : LiveViews()) {
		view->m_columnDefs = SavedColumnDefs();
		view->FitTrackColumns();
	}
}

// The room shared among these track columns (FitColumnWidths): the locked ones at their widths (LockedWidth), and the
// others by their weights.
std::vector<int> PlaylistView::FitTrackWidths(const std::vector<size_t>& columns, const std::vector<float>& weights, int available) const {
	std::vector<std::optional<int>> locked;
	for (const size_t column : columns) {
		const size_t index = column - kFirstTrackColumn;
		locked.push_back(index < m_layout.columns.size() ? LockedWidth(m_layout.columns[index]) : std::nullopt);
	}
	return FitColumnWidths(weights, locked, available, Scaled(kMinFitColumnWidth));
}

// The width a column needs so that nothing in it is cut: its title, and every cell of the rows on screen. Only those
// rows are measured, so a drag starts at once in a playlist of thousands of tracks.
int PlaylistView::ColumnContentWidth(size_t column) {
	CClientDC dc(m_hWnd);
	int width = 0;
	if (m_settings.showColumnHeaders) {
		pfc::string8 title;
		GetColumnText(column, title);
		if (!title.is_empty()) {
			SelectObjectScope fontScope(dc, static_cast<HGDIOBJ>(GetHeaderCtrl().GetFont()));
			const pfc::stringcvt::string_os_from_utf8 wide(title);
			// Windows puts a header title three edge widths in from each side (DrawHeaderTitle).
			width = m_text.Width(CDCHandle(dc), View(wide)) + 6 * GetSystemMetrics(SM_CXEDGE);
		}
	}
	size_t base = 0;
	size_t count = 0;
	if (GetItemRange(GetClientRectHook(), base, count)) {
		for (size_t item = base; item < base + count && item < GetItemCount(); ++item) {
			width = (std::max)(width, CellContentWidth(item, column, CDCHandle(dc)));
		}
	}
	return width;
}

// An edge drag of a track column can be undone. The cover column's edge sets the album art size of every panel instead.
LRESULT PlaylistView::OnHeaderBeginTrack(int, LPNMHDR header, BOOL& handled) {
	handled = FALSE;
	m_dividerDrag.reset();
	const size_t column = static_cast<size_t>(reinterpret_cast<NMHEADER*>(header)->iItem);
	if (column >= kFirstTrackColumn) {
		// The panel takes the keyboard, as for a column drag, so Ctrl+Z reaches it.
		SetFocus();
		m_columnsBeforeDrag = CaptureColumnState();
	}
	return 0;
}

// The work waits for a posted message (OnColumnDragEnded): the header still handles the drag here and asks for its last
// width after this notice, so the columns must not be rebuilt yet.
LRESULT PlaylistView::OnHeaderEndTrack(int, LPNMHDR header, BOOL& handled) {
	handled = FALSE;
	PostMessage(kColumnDragEndedMessage, static_cast<WPARAM>(reinterpret_cast<NMHEADER*>(header)->iItem));
	return 0;
}

// Never left to the list control. It would size the cover column to its text, which is empty, and a track column without
// regard to the others, so the columns would no longer fill the panel. The cover and info columns keep their width.
LRESULT PlaylistView::OnHeaderDividerDoubleClick(int, LPNMHDR header, BOOL& handled) {
	const int column = reinterpret_cast<NMHEADER*>(header)->iItem;
	handled = TRUE;
	if (column >= static_cast<int>(kFirstTrackColumn) && static_cast<size_t>(column) < GetColumnCount()) FitColumnToContent(static_cast<size_t>(column));
	return 0;
}

LRESULT PlaylistView::OnColumnDragEnded(UINT, WPARAM column, LPARAM, BOOL&) {
	// The dragged size is the one saved now, so the blocks keep their heights and nothing on screen moves.
	m_dragCoverSize.reset();
	m_dividerDrag.reset();
	if (IsCoverDrag(column)) {
		ApplyCoverColumnWidth();
	} else if (m_autoSizeColumns) {
		// A track column's drag took its width from its neighbor, so the widths on screen become the proportions.
		if (column >= kFirstTrackColumn) SaveTrackColumnWeights();
		CaptureColumnWidths();
		FitTrackColumns();
	}
	if (std::optional<ColumnState> before = std::exchange(m_columnsBeforeDrag, std::nullopt); before && column >= kFirstTrackColumn) {
		RememberColumnState(std::move(*before));
	}
	return 0;
}
