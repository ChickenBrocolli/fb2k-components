#include "stdafx.h"

#include "view/playlist_view_internal.h"
#include "view/panel_drop.h"

namespace {

// The panel's own drag (DragStepOf). A release over the panel is cancelled for Windows and handled by RunDragDrop. One
// over another GroupPlaylist panel is a drop there (OnDrop).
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
		CPoint point;
		const bool pointed = (keys & MK_LBUTTON) == 0 && GetCursorPos(&point);
		switch (DragStepOf(escapePressed, (keys & MK_LBUTTON) != 0, (keys & MK_RBUTTON) != 0, m_effect != DROPEFFECT_NONE && pointed, pointed && ShowsAt(m_panel, point))) {
		case DragStep::Continue: return S_OK;
		case DragStep::ReleaseOnPanel:
			releasedOnPanel = point;
			return DRAGDROP_S_CANCEL;
		case DragStep::ReleaseElsewhere: return DRAGDROP_S_DROP;
		default: return DRAGDROP_S_CANCEL;
		}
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

// A copy from a panel and an insert from elsewhere alike: the tracks take the place, selected, and one Ctrl+Z takes
// them out again.
void InsertDropped(playlist_manager& playlists, t_size playlist, t_size at, metadb_handle_list_cref tracks) {
	playlists.playlist_undo_backup(playlist);
	playlists.playlist_clear_selection(playlist);
	playlists.playlist_insert_items(playlist, at, tracks, pfc::bit_array_true());
}

} // namespace

// A click on the pinned header acts on its group, as on the group's own header,
// and never on the row hidden under it.
LRESULT PlaylistView::OnPinnedHeaderButton(UINT message, WPARAM, LPARAM position, BOOL& handled) {
	const PanelPart part = PartAt(CPoint(position));
	if (part.kind != PanelPartKind::PinnedHeader) {
		handled = FALSE;
		return 0;
	}
	const size_t first = part.item;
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
	const PanelPart part = PartAt(CPoint(position));
	size_t first = 0;
	size_t count = 0;
	if (IsCoverColumn(part)) {
		const auto [blockFirst, blockEnd] = m_groups.BlockItems(BlockOf(part));
		first = blockFirst;
		count = blockEnd - blockFirst;
	} else if (const std::optional<size_t> level = SectionLevelOf(part)) {
		const auto [sectionFirst, sectionEnd] = SectionRangeOf(part.item, *level);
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
	// Label lines lie across the whole row. In the cover column a press belongs to the cover (OnCoverButtonDown, PartAt).
	const PanelPart part = PartAt(CPoint(position));
	const std::optional<size_t> level = SectionLevelOf(part);
	if ((keys & (MK_CONTROL | MK_SHIFT)) != 0) {
		if (!level) return 0;
		const auto [first, end] = SectionRangeOf(part.item, *level);
		SetFocus();
		SelectPartWithModifiers(keys, first, end - first);
		handled = TRUE;
		return 0;
	}
	if (part.kind == PanelPartKind::GroupHeader) {
		const size_t count = ResolveGroupRange2(part.item);
		if (count > 0) SetSelection(pfc::bit_array_true(), pfc::bit_array_range(part.item, count));
	} else if (level) {
		const auto [first, end] = SectionRangeOf(part.item, *level);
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
	// libPPUI's drag source cancels a right-button drag at once (DragStepOf).
	if (isRightClick) {
		// A drag that entered from elsewhere and was dropped elsewhere left its facts behind.
		m_outsideDrag = Drag{};
		__super::RunDragDrop(origin, isRightClick);
		return;
	}
	m_pressedSection.reset();
	Drag drag;
	drag.fromPanel = true;
	drag.playlist = ActivePlaylistKey();
	const PanelPart part = PartAt(PointAbsToClient(origin));
	if (part.kind == PanelPartKind::GroupHeader || part.kind == PanelPartKind::PinnedHeader) {
		drag.unit = DragUnit::Album;
	} else if (part.kind == PanelPartKind::CoverPicture) {
		drag.unit = DragUnit::Cover;
	} else if (const std::optional<size_t> level = SectionLevelOf(part)) {
		drag.unit = DragUnit::Section;
		drag.level = *level;
	}
	size_t selected = 0;
	for (size_t item = 0; item < GetItemCount(); ++item) {
		if (!IsItemSelected(item)) continue;
		if (selected++ == 0) drag.first = item;
		drag.last = item;
	}
	drag.oneRun = selected > 0 && drag.last - drag.first + 1 == selected;
	metadb_handle_list tracks;
	m_playlists->activeplaylist_get_selected_items(tracks);
	const pfc::vartoggle_t<std::optional<PanelDrag>> running(RunningPanelDrag(), PanelDrag{ drag, tracks });
	const pfc::com_ptr_t<DragSource> source = new DragSource(m_hWnd);
	DWORD effect = DROPEFFECT_NONE;
	DoDragDrop(MakeDataObject().get_ptr(), source.get_ptr(), DragDropSourceEffects(), &effect);
	for (PlaylistView* view : LiveViews()) view->EraseDropLine();
	if (!source->releasedOnPanel) return;
	CPoint point = *source->releasedOnPanel;
	ScreenToClient(&point);
	DropPanelDrag(point);
}

// The running panel drag is released on this panel, whichever panel it started in. The drag is over before the playlist
// changes, so the rows moving under the pointer bring no line back (PlaceDropMarkAgain).
void PlaylistView::DropPanelDrag(CPoint clientPoint) {
	const DropResult drop = DropHere(clientPoint);
	// MakeDropReorderPermutation asks InsertIndexFromPoint, so DropAt, again at the same point.
	pfc::array_t<size_t> order;
	const bool moves = drop.action == DropAction::Reorder && MakeDropReorderPermutation(order, clientPoint);
	const std::optional<PanelDrag> dropped = std::exchange(RunningPanelDrag(), std::nullopt);
	if (moves) RequestReorder(order.get_ptr(), order.get_size());
	else if (drop.action == DropAction::Copy) InsertDropped(*m_playlists, m_playlists->get_active_playlist(), drop.index, dropped->tracks);
}

// The list control repaints only around its own drop line when a drag ends, which can be out of sight while the panel's
// line, under a header or label, still shows (RenderOverlay2).
void PlaylistView::EraseDropLine() {
	if (!m_dropLineDrawnAbs) return;
	InvalidateRect(DropMarkerRect(*m_dropLineDrawnAbs - GetViewOffset().y));
	m_dropLineDrawnAbs.reset();
}

DropResult PlaylistView::DropHere(CPoint clientPoint) const {
	const std::optional<PinnedHeader> pinned = FindPinnedHeader();
	const CPoint point(clientPoint.x, DropPointY(clientPoint.y, GetClientRectHook().top, pinned ? std::optional<int>(pinned->rect.bottom) : std::nullopt));
	DropRows rows;
	rows.y = PointClientToAbs(point).y;
	rows.count = GetItemCount();
	rows.rowsBottom = GetViewAreaHeight();
	rows.row = IndexFromPointAbs(rows.y);
	if (rows.row < rows.count) {
		const CRect row = GetItemRectAbs(rows.row);
		rows.rowTop = row.top;
		rows.rowContentBottom = row.bottom;
	}
	rows.span = [this](size_t first, size_t end) { return std::make_pair(GetItemOffsetAbs(first), GetItemBottomOffsetAbs(end - 1)); };
	const std::optional<PanelDrag>& running = RunningPanelDrag();
	return DropAt(running ? running->drag : m_outsideDrag, ShownForDrop(), m_groups, ShowsGroups(), rows);
}

ShownPlaylist PlaylistView::ShownForDrop() const {
	return { ActivePlaylistKey(), ActivePlaylistAllows(playlist_lock::filter_add), ActivePlaylistAllows(playlist_lock::filter_reorder) };
}

// The list control asks this for the drop mark it shows while dragging, and SIZE_MAX hides the mark. The pinned header
// lies in the strip at the top where the list scrolls during a drag, and the line moves with the rows as they scroll
// (PlaceDropMarkAgain). libPPUI's "inside" mark, a drop onto a row, is never used.
t_size PlaylistView::InsertIndexFromPointEx(const CPoint& point, bool& inside) const {
	inside = false;
	m_drop = DropHere(point);
	return m_drop.index;
}

int PlaylistView::DropLineAbs(const DropResult& drop) const {
	if (drop.lineDown) return GetItemOffsetAbs(drop.index) + static_cast<int>(*drop.lineDown) * GetItemHeight();
	return drop.index > 0 ? GetItemBottomOffsetAbs(drop.index - 1) : 0;
}

void PlaylistView::RequestReorder(size_t const* order, size_t count) {
	if (!ActivePlaylistAllows(playlist_lock::filter_reorder)) return;
	m_playlists->activeplaylist_undo_backup();
	m_playlists->activeplaylist_reorder_items(order, count);
}

// The Delete key, and Cut.
void PlaylistView::RequestRemoveSelection() {
	if (!ActivePlaylistAllows(playlist_lock::filter_remove)) return;
	m_playlists->activeplaylist_undo_backup();
	m_playlists->activeplaylist_remove_selection();
}

// Asked as a drag enters the panel, for the cursor it shows over the panel (DropEffectOf). Of the panel's own drags only
// one from a cover gets here: the list control answers for the others itself. A drag from another GroupPlaylist panel is
// known already (RunningPanelDrag). One from elsewhere is files and folders from Explorer, or anything else foobar2000
// can read as tracks. Folders, usually whole albums, go to album boundaries.
PlaylistView::dragDropAccept_t PlaylistView::DragDropAccept2(IDataObject* data) {
	const std::optional<PanelDrag>& running = RunningPanelDrag();
	if (!running) {
		m_outsideDrag = Drag{};
		m_outsideDrag.readable = playlist_incoming_item_filter::get()->process_dropped_files_check(data);
		if (m_outsideDrag.readable && DropHoldsFolder(data)) m_outsideDrag.unit = DragUnit::Album;
	}
	const DropEffect effect = DropEffectOf(running ? running->drag : m_outsideDrag, ShownForDrop());
	dragDropAccept_t accept;
	accept.dwEFfect = effect == DropEffect::Move ? DROPEFFECT_MOVE : effect == DropEffect::Copy ? DROPEFFECT_COPY : DROPEFFECT_NONE;
	accept.showDropMark = effect != DropEffect::None;
	return accept;
}

// A drag from another GroupPlaylist panel moves or copies its tracks as in the panel it started in, which then does
// nothing itself. For one from elsewhere, reading the files can take a while, so they are inserted when foobar2000 has
// them, into the playlist that was active at the drop, wherever it stands by then. Nothing changes when that playlist is
// gone or locked by then, or when the files hold no track.
void PlaylistView::OnDrop(IDataObject* data, CPoint screenPoint) {
	CPoint point = screenPoint;
	ScreenToClient(&point);
	if (RunningPanelDrag()) {
		DropPanelDrag(point);
		return;
	}
	const DropResult drop = DropHere(point);
	m_outsideDrag = Drag{};
	if (drop.action != DropAction::Insert) return;
	const size_t index = drop.index;
	auto notify = process_locations_notify::create([target = ActivePlaylistGuid(), index](metadb_handle_list_cref tracks) {
		const auto playlists = playlist_manager_v5::get();
		const t_size playlist = playlists->find_playlist_by_guid(target);
		if (playlist == pfc_infinite || tracks.get_count() == 0 || !PlaylistAllows(playlist, playlist_lock::filter_add)) return;
		InsertDropped(*playlists, playlist, (std::min)(index, playlists->playlist_get_item_count(playlist)), tracks);
	});
	playlist_incoming_item_filter_v2::get()->process_dropped_files_async(data, playlist_incoming_item_filter_v2::op_flag_delay_ui, core_api::get_main_window(), notify);
}

// Selected tracks dragged out to another component's panel or to Explorer carry the same data as Copy (CopySelection).
// A GroupPlaylist panel never reads it: it moves or copies the tracks of RunningPanelDrag. The list control allows a
// move so that reorder works, so Explorer is told to copy by default. A drag to a folder on the same drive then does
// not take the files away from the library.
pfc::com_ptr_t<IDataObject> PlaylistView::MakeDataObject() {
	metadb_handle_list items;
	m_playlists->activeplaylist_get_selected_items(items);
	auto data = ole_interaction::get()->create_dataobject(items);
	static const UINT preferredEffect = RegisterClipboardFormat(CFSTR_PREFERREDDROPEFFECT);
	IDataObjectUtils::SetDataObjectDWORD(data, preferredEffect, DROPEFFECT_COPY);
	return data;
}
