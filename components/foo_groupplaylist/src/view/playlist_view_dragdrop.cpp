#include "stdafx.h"

#include "view/playlist_view_internal.h"

namespace {

// The list control's own drag source takes a release anywhere inside the panel's rectangle as a reorder,
// even over a window on top of the panel (an Explorer window, a floating window), which then never gets
// the drop. This one reorders only when the window under the pointer is the panel or one of its children.
class DragSource : public ImplementCOMRefCounter<IDropSource> {
public:
	explicit DragSource(HWND panel) : m_panel(panel) {}
	std::optional<CPoint> releasedOnPanel;
	COM_QI_BEGIN()
		COM_QI_ENTRY(IUnknown)
		COM_QI_ENTRY(IDropSource)
	COM_QI_END()
	HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD effect) override {
		m_effect = effect;
		return DRAGDROP_S_USEDEFAULTCURSORS;
	}
	HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escapePressed, DWORD keys) override {
		if (escapePressed || (keys & MK_RBUTTON) != 0) return DRAGDROP_S_CANCEL;
		if ((keys & MK_LBUTTON) != 0) return S_OK;
		if (m_effect == DROPEFFECT_NONE) return DRAGDROP_S_CANCEL;
		CPoint point;
		if (!GetCursorPos(&point)) return DRAGDROP_S_CANCEL;
		const HWND under = WindowFromPoint(point);
		if (under == m_panel || IsChild(m_panel, under)) {
			releasedOnPanel = point;
			return DRAGDROP_S_CANCEL;
		}
		return DRAGDROP_S_DROP;
	}
private:
	HWND m_panel;
	DWORD m_effect = DROPEFFECT_NONE;
};

// True when the dragged things are files from Explorer and at least one of them is a folder.
bool DropHoldsFolder(IDataObject* data) {
	FORMATETC format = { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
	STGMEDIUM medium = {};
	if (FAILED(data->GetData(&format, &medium))) return false;
	bool folder = false;
	const HDROP drop = static_cast<HDROP>(medium.hGlobal);
	const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
	for (UINT index = 0; index < count && !folder; ++index) {
		wchar_t path[MAX_PATH * 4] = {};
		if (DragQueryFileW(drop, index, path, static_cast<UINT>(std::size(path))) == 0) continue;
		const DWORD attributes = GetFileAttributesW(path);
		folder = attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
	}
	ReleaseStgMedium(&medium);
	return folder;
}

} // namespace

// The label level of the label line under the point, with the item that carries the label.
// Empty label texts take no line, as in RenderSubgroupLabels.
std::optional<size_t> PlaylistView::LabelLevelAtPoint(CPoint clientPoint, size_t& item) const {
	if (!ItemFromPoint(clientPoint, item) || item >= m_groups.ItemCount()) return std::nullopt;
	const GroupModel::Label* label = m_groups.LabelAt(item);
	if (!label) return std::nullopt;
	const int rowHeight = GetItemHeight();
	const int offset = clientPoint.y - GetItemRect(item).top;
	if (offset < 0 || offset >= LabelLinesAbove(item) * rowHeight) return std::nullopt;
	int line = offset / rowHeight;
	pfc::string8_fastalloc text;
	for (size_t level = label->firstLevel; level < m_subgroupScripts.size(); ++level) {
		if (!m_groups.IsLevelShown(item, level)) continue;
		FormatShown(item, m_subgroupScripts[level], text);
		if (text.is_empty()) continue;
		if (line-- == 0) return level;
	}
	return std::nullopt;
}

// Where an album or a section goes: before the album or section under the point when the point is in
// its upper half, after it otherwise. A point on an album header counts as the album's top.
// The row is found from the full row heights, as in CoverBlockAt: the part of a cover below its track rows
// belongs to the block's last row, though the list control sees no row there.
size_t PlaylistView::DropIndexAt(CPoint clientPoint, DragUnit unit, size_t level) const {
	size_t item = 0;
	if (GroupHeaderFromPoint2(clientPoint, item)) return item;
	item = IndexFromPointAbs(PointClientToAbs(clientPoint).y);
	if (item >= m_groups.ItemCount()) return GetItemCount();
	std::pair<size_t, size_t> range;
	switch (unit) {
	case DragUnit::Section: range = SectionRangeOf(item, level); break;
	case DragUnit::Cover: {
		const size_t block = m_groups.BlockIndexOf(item);
		const size_t blockFirst = m_groups.BlockAt(block).firstItem;
		range = { blockFirst, blockFirst + m_groups.BlockSize(block) };
		break;
	}
	default: range = AlbumRangeOf(item); break;
	}
	const auto [first, end] = range;
	const int top = GetItemOffsetAbs(first);
	const int bottom = GetItemOffsetAbs(end - 1) + GetItemHeight2(end - 1);
	return PointClientToAbs(clientPoint).y < (top + bottom) / 2 ? first : end;
}

// A click on the pinned header acts on its group, as on the group's own header,
// and never on the row hidden under it.
LRESULT PlaylistView::OnPinnedHeaderButton(UINT message, WPARAM, LPARAM position, BOOL& handled) {
	const std::optional<PinnedHeader> pinned = FindPinnedHeader();
	const CPoint point(position);
	if (!pinned || !IsOnPinnedHeader(point)) {
		handled = FALSE;
		return 0;
	}
	const size_t first = pinned->firstItem;
	const size_t count = ResolveGroupRange2(first);
	SetFocus();
	if (message == WM_RBUTTONDOWN) SelectForMenu(first, count);
	else if (count > 0) SetSelection(pfc::bit_array_true(), pfc::bit_array_range(first, count));
	if (message == WM_LBUTTONDBLCLK && count > 0) ExecuteDefaultActionGroup(first, count);
	return 0;
}

// A right click selects what is under it for the menu. When the selection already holds all of it, the selection
// stays, so the menu can act on several albums, sections or covers at once, as on several selected tracks.
void PlaylistView::SelectForMenu(size_t first, size_t count) {
	if (count == 0) return;
	const pfc::bit_array_range range(first, count);
	if (GetSelectedCount(range) != count) SetSelection(pfc::bit_array_true(), range);
}

// A right click on a label row takes its section and one on a cover takes the cover's tracks, as a left click
// does. Left to the list control, the click would select only the track under the pointer. A right click on an
// album header is the list control's own and selects the album.
LRESULT PlaylistView::OnPartRightButtonDown(UINT, WPARAM, LPARAM position, BOOL& handled) {
	const CPoint point(position);
	size_t first = 0;
	size_t count = 0;
	size_t item = 0;
	if (const std::optional<size_t> block = CoverColumnBlockAt(point)) {
		first = m_groups.BlockAt(*block).firstItem;
		count = m_groups.BlockSize(*block);
	} else if (const std::optional<size_t> level = LabelLevelAtPoint(point, item)) {
		const auto [sectionFirst, sectionEnd] = SectionRangeOf(item, *level);
		first = sectionFirst;
		count = sectionEnd - sectionFirst;
	} else {
		handled = FALSE;
		return 0;
	}
	SetFocus();
	SelectForMenu(first, count);
	SetFocusItem(first);
	return 0;
}

// The list control starts a move only from tracks that are already selected. A press on an album header
// would start a selection box, and a press on a label row would select one track. Selecting the album or
// the section here first lets one press and drag move it. With Ctrl or Shift an album header is the list control's
// own, and a label row takes its whole section the same way (SelectPartWithModifiers).
LRESULT PlaylistView::OnHeaderButtonDown(UINT, WPARAM keys, LPARAM position, BOOL& handled) {
	handled = FALSE;
	m_pressedSection.reset();
	const CPoint point(position);
	// Label lines lie across the whole row. In the cover column a press belongs to the cover (OnCoverButtonDown).
	if (CoverColumnBlockAt(point)) return 0;
	size_t item = 0;
	if ((keys & (MK_CONTROL | MK_SHIFT)) != 0) {
		if (GroupHeaderFromPoint2(point, item)) return 0;
		const std::optional<size_t> level = LabelLevelAtPoint(point, item);
		if (!level) return 0;
		const auto [first, end] = SectionRangeOf(item, *level);
		SetFocus();
		SelectPartWithModifiers(keys, first, end - first);
		handled = TRUE;
		return 0;
	}
	if (GroupHeaderFromPoint2(point, item)) {
		const size_t count = ResolveGroupRange2(item);
		if (count > 0) SetSelection(pfc::bit_array_true(), pfc::bit_array_range(item, count));
	} else if (const std::optional<size_t> level = LabelLevelAtPoint(point, item)) {
		const auto [first, end] = SectionRangeOf(item, *level);
		SetSelection(pfc::bit_array_true(), pfc::bit_array_range(first, end - first));
		m_pressedSection = std::make_pair(first, end);
	}
	return 0;
}

// On a click without a drag the list control selects only the track under the label row when the
// button comes up. The section is selected again once the list control is done with the message.
LRESULT PlaylistView::OnLabelButtonUp(UINT, WPARAM, LPARAM, BOOL& handled) {
	handled = FALSE;
	if (m_pressedSection) PostMessage(kSelectSectionMessage);
	return 0;
}

LRESULT PlaylistView::OnSelectPressedSection(UINT, WPARAM, LPARAM, BOOL&) {
	if (!m_pressedSection) return 0;
	const auto [first, end] = *m_pressedSection;
	m_pressedSection.reset();
	if (end <= GetItemCount() && first < end) SetSelection(pfc::bit_array_true(), pfc::bit_array_range(first, end - first));
	return 0;
}

// A drag that starts on an album header moves the album, one that starts on a label row moves that section,
// and one that starts on a cover moves the cover's tracks. Each is dropped only at boundaries of its own kind.
// The list control passes the origin in list coordinates (PointClientToAbs), not client coordinates.
void PlaylistView::RunDragDrop(const CPoint& origin, bool isRightClick) {
	if (isRightClick) {
		// A folder dragged in from Explorer and dropped elsewhere left its unit behind.
		m_dragUnit = DragUnit::Tracks;
		__super::RunDragDrop(origin, isRightClick);
		return;
	}
	size_t item = 0;
	m_pressedSection.reset();
	m_dragUnit = DragUnit::Tracks;
	const CPoint clientOrigin = PointAbsToClient(origin);
	if (GroupHeaderFromPoint2(clientOrigin, item)) {
		m_dragUnit = DragUnit::Album;
	} else if (CoverBlockAt(clientOrigin)) {
		m_dragUnit = DragUnit::Cover;
	} else if (const std::optional<size_t> level = LabelLevelAtPoint(clientOrigin, item)) {
		m_dragUnit = DragUnit::Section;
		m_dragLevel = *level;
	}
	const pfc::com_ptr_t<DragSource> source = new DragSource(m_hWnd);
	DWORD effect = DROPEFFECT_NONE;
	// Worked out once: the list control asks InsertIndexFromPointEx on every mouse move.
	pfc::vartoggle_t<std::optional<DraggedTracks>> reordering(m_dragged, SelectedTracks());
	DoDragDrop(MakeDataObject().get_ptr(), source.get_ptr(), DragDropSourceEffects(), &effect);
	// The list control repaints only around its own drop line when the drag ends, which can be out of sight while the
	// panel's line, under a header or label, still shows (RenderOverlay2).
	if (m_dropLineDrawnAbs) {
		InvalidateRect(DropMarkerRect(*m_dropLineDrawnAbs - GetViewOffset().y));
		m_dropLineDrawnAbs.reset();
	}
	if (source->releasedOnPanel) {
		CPoint point = *source->releasedOnPanel;
		ScreenToClient(&point);
		pfc::array_t<size_t> order;
		// SIZE_MAX: a drop that leaves the order as it is. MakeDropReorderPermutation would take it for the end.
		if (InsertIndexFromPoint(point) != SIZE_MAX && MakeDropReorderPermutation(order, point)) RequestReorder(order.get_ptr(), order.get_size());
	}
	m_dragUnit = DragUnit::Tracks;
}

// The list control asks this both for the drop line it draws while dragging and for the place the
// dragged tracks go. During an album or section drag both snap to the nearest boundary of that kind.
// While the selection is moved inside the panel, a place right above or below it, where a drop would change nothing,
// gives SIZE_MAX, which shows no line: a line there would promise a move.
t_size PlaylistView::InsertIndexFromPointEx(const CPoint& point, bool& inside) const {
	inside = false;
	const t_size index = m_dragUnit == DragUnit::Tracks ? __super::InsertIndexFromPointEx(point, inside) : DropIndexAt(point, m_dragUnit, m_dragLevel);
	if (DropLeavesOrder(index)) return SIZE_MAX;
	return index;
}

// True while the panel moves a selection that is one run of tracks and index is at its top or bottom or inside it.
// A selection in several runs is gathered by any drop.
bool PlaylistView::DropLeavesOrder(size_t index) const {
	return m_dragged && m_dragged->oneRun && index >= m_dragged->first && index <= m_dragged->last + 1;
}

// The first and last selected track, and whether the selection is one run of tracks.
std::optional<PlaylistView::DraggedTracks> PlaylistView::SelectedTracks() const {
	const size_t count = GetItemCount();
	size_t first = SIZE_MAX;
	size_t last = 0;
	size_t selected = 0;
	for (size_t item = 0; item < count; ++item) {
		if (!IsItemSelected(item)) continue;
		if (first == SIZE_MAX) first = item;
		last = item;
		++selected;
	}
	if (selected == 0) return std::nullopt;
	return DraggedTracks{ first, last, last - first + 1 == selected };
}

// Where the drop line for index goes. The list control draws it under the track before the place, which is above the
// album header and the label lines of the track after it. Moved tracks go where their tags put them: tracks of that
// album go under its header, and tracks of a section under that section's label. The line goes there, under each header
// and label line that holds all the dragged tracks, so it shows where they will appear.
// Tracks dragged in from elsewhere may start a group of their own; their line stays where the list control puts it.
int PlaylistView::DropLineOffsetAbs(size_t index) const {
	const int underPrevious = index > 0 ? GetItemBottomOffsetAbs(index - 1) : 0;
	if (!m_dragged || m_ungrouped || index >= m_groups.ItemCount()) return underPrevious;
	const auto holdsDragged = [&](std::pair<size_t, size_t> range) { return m_dragged->first >= range.first && m_dragged->last < range.second; };
	const std::pair<size_t, size_t> album = AlbumRangeOf(index);
	if (album.first == index && !holdsDragged(album)) return underPrevious;
	int y = GetItemOffsetAbs(index);
	const GroupModel::Label* label = m_groups.LabelAt(index);
	if (!label) return y;
	pfc::string8_fastalloc text;
	for (size_t level = label->firstLevel; level < m_subgroupScripts.size(); ++level) {
		if (!m_groups.IsLevelShown(index, level)) continue;
		FormatShown(index, m_subgroupScripts[level], text);
		if (text.is_empty()) continue;
		if (!holdsDragged(SectionRangeOf(index, level))) break;
		y += GetItemHeight();
	}
	return y;
}

void PlaylistView::RequestReorder(size_t const* order, size_t count) {
	m_playlists->activeplaylist_undo_backup();
	m_playlists->activeplaylist_reorder_items(order, count);
}

void PlaylistView::RequestRemoveSelection() {
	m_playlists->activeplaylist_undo_backup();
	m_playlists->activeplaylist_remove_selection();
}

// Files and folders dragged in from Explorer, or anything else foobar2000 can read as tracks.
// Dropped files go before or after the row under the point. Dropped folders, usually whole albums,
// go before or after the album under the point (DropIndexAt).
PlaylistView::dragDropAccept_t PlaylistView::DragDropAccept2(IDataObject* data) {
	dragDropAccept_t accept;
	if (m_coverDragActive) {
		accept.dwEFfect = DROPEFFECT_MOVE;
		accept.showDropMark = true;
		return accept;
	}
	// A locked playlist (an autoplaylist, for one) that takes no added tracks shows the no-drop cursor,
	// as the right-click menu greys out Paste for it (track_menu.cpp). The drop would add nothing.
	if ((m_playlists->activeplaylist_lock_get_filter_mask() & playlist_lock::filter_add) != 0) return accept;
	if (playlist_incoming_item_filter::get()->process_dropped_files_check(data)) {
		accept.dwEFfect = DROPEFFECT_COPY;
		accept.showDropMark = true;
		// The drop mark and OnDrop both come from InsertIndexFromPointEx, so the tracks land where the line was drawn.
		m_dragUnit = DropHoldsFolder(data) ? DragUnit::Album : DragUnit::Tracks;
	}
	return accept;
}

// Reading the files can take a while, so they are inserted when foobar2000 has them, into the playlist
// that was active at the drop.
void PlaylistView::OnDrop(IDataObject* data, CPoint screenPoint) {
	CPoint point = screenPoint;
	ScreenToClient(&point);
	const size_t index = (std::min)(InsertIndexFromPoint(point), GetItemCount());
	m_dragUnit = DragUnit::Tracks;
	const t_size playlist = m_playlists->get_active_playlist();
	auto playlists = m_playlists;
	auto notify = process_locations_notify::create([playlists, playlist, index](metadb_handle_list_cref tracks) {
		if (playlist >= playlists->get_playlist_count()) return;
		const t_size at = (std::min)(index, playlists->playlist_get_item_count(playlist));
		playlists->playlist_clear_selection(playlist);
		playlists->playlist_insert_items(playlist, at, tracks, pfc::bit_array_true());
	});
	playlist_incoming_item_filter_v2::get()->process_dropped_files_async(data, playlist_incoming_item_filter_v2::op_flag_delay_ui, core_api::get_main_window(), notify);
}

// Selected tracks dragged out to another panel or to Explorer carry the same data as Copy (CopySelection).
// A drop inside this panel only reorders and never reads it. The list control allows a move so that reorder
// works, so Explorer is told to copy by default. A drag to a folder on the same drive then does not take the
// files away from the library.
pfc::com_ptr_t<IDataObject> PlaylistView::MakeDataObject() {
	metadb_handle_list items;
	m_playlists->activeplaylist_get_selected_items(items);
	auto data = ole_interaction::get()->create_dataobject(items);
	static const UINT preferredEffect = RegisterClipboardFormat(CFSTR_PREFERREDDROPEFFECT);
	IDataObjectUtils::SetDataObjectDWORD(data, preferredEffect, DROPEFFECT_COPY);
	return data;
}
