#include "stdafx.h"

#include "view/playlist_view_internal.h"

namespace {

constexpr unsigned kPlaylistCallbacks =
	playlist_callback_single::flag_on_items_added |
	playlist_callback_single::flag_on_items_reordered |
	playlist_callback_single::flag_on_items_removing |
	playlist_callback_single::flag_on_items_removed |
	playlist_callback_single::flag_on_items_selection_change |
	playlist_callback_single::flag_on_item_focus_change |
	playlist_callback_single::flag_on_items_modified |
	playlist_callback_single::flag_on_items_modified_fromplayback |
	playlist_callback_single::flag_on_items_replaced |
	playlist_callback_single::flag_on_item_ensure_visible |
	playlist_callback_single::flag_on_playlist_switch;

constexpr unsigned kPlaybackCallbacks =
	play_callback::flag_on_playback_new_track |
	play_callback::flag_on_playback_stop |
	play_callback::flag_on_playback_pause |
	play_callback::flag_on_playback_time |
	play_callback::flag_on_playback_seek;

} // namespace

// Both callback bases start with no events. Events are on only while the window exists,
// so no callback has to check for a missing window.
PlaylistView::PlaylistView()
	: playlist_callback_single_impl_base(0), play_callback_impl_base(0),
	  m_columnDefs(SavedColumnDefs()),
	  m_presets(LoadPresets()),
	  m_covers([this](const std::string& path) {
		  if (!m_hWnd) return;
		  InvalidateCoversOf(path);
		  if (!m_coverLoadsPosted) m_coverLoadsPosted = PostMessage(kCoverLoadsMessage) != FALSE;
	  }) {
	LiveViews().push_back(this);
	m_default.preset = FindDefaultGroupPreset(m_presets);
	SelectPreset(m_default.preset);
}

PlaylistView::~PlaylistView() {
	auto& views = LiveViews();
	views.erase(std::remove(views.begin(), views.end(), this), views.end());
}

void PlaylistView::AttachToPlaylist() {
	SetPlaylistStyle();
	// HDS_BUTTONS makes the header report clicks, which sort the playlist (OnColumnHeaderClick).
	InitializeHeaderCtrl(HDS_FULLDRAG | (m_settings.dragColumns ? HDS_DRAGDROP : 0) | HDS_BUTTONS);
	SetWindowSubclass(GetHeaderCtrl(), HeaderProc, 0, reinterpret_cast<DWORD_PTR>(this));
	UpdateHeaderLayout();
	RebuildColumns();
	set_callback_flags(kPlaylistCallbacks);
	play_callback_reregister(kPlaybackCallbacks);
	ApplyPlaylistPreset();
	EnterPlaylistColumns();
	OnPlaylistContentChanged();
	RestoreScrollPosition();
}

void PlaylistView::RefreshPlayingRow() {
	t_size playlist = 0;
	t_size item = 0;
	if (!m_hWnd || !m_playlists->get_playing_item_location(&playlist, &item)) return;
	if (playlist == m_playlists->get_active_playlist() && item < GetItemCount()) InvalidateTrackRows(pfc::bit_array_one(item));
}

// A new track, a pause or a stop shows only in the track rows (FormatShown leaves playback out of headers, labels and
// cover text): the row drawn as playing until now, and the row playing now.
void PlaylistView::RefreshPlayingState() {
	if (!m_hWnd) return;
	if (m_playingRowDrawn && *m_playingRowDrawn < GetItemCount()) InvalidateTrackRows(pfc::bit_array_one(*m_playingRowDrawn));
	RefreshPlayingRow();
}

// The tracks' own rows on screen: not their label rows above, and not the cover and info columns beside them, which
// show the block.
void PlaylistView::InvalidateTrackRows(const bit_array& items) {
	size_t first = 0;
	size_t count = 0;
	if (!GetItemRangeAbs(GetVisibleRectAbs(), first, count)) return;
	const size_t end = first + count;
	for (size_t item = items.find_first(true, first, end); item < end; item = items.find_next(true, item, end)) {
		CRect row = GetItemRect(item);
		if (item < m_groups.ItemCount()) row.top += LabelLinesAbove(item) * GetItemHeight();
		CRgn region;
		region.CreateRectRgnIndirect(row);
		for (const size_t column : { kCoverColumn, kInfoColumn }) {
			const CRect cell = GetSubItemRect(item, column);
			if (cell.Width() <= 0) continue;
			CRgn beside;
			beside.CreateRectRgn(cell.left, row.top, cell.right, row.bottom);
			region.CombineRgn(beside, RGN_DIFF);
		}
		InvalidateRgn(region, FALSE);
	}
}

bool PlaylistView::IsPlayingDurationCell(size_t item, size_t subItem) const {
	return subItem < m_listColumns.size() && m_listColumns[subItem].kind == ColumnKind::Duration && IsPlayingItem(item);
}

// A click on the Duration cell of the playing track switches between time played and time left. The click still goes on
// to the list control, so it also selects the row as usual.
LRESULT PlaylistView::OnDurationButtonDown(UINT, WPARAM, LPARAM position, BOOL& handled) {
	handled = FALSE;
	const PanelPart part = PartAt(CPoint(position));
	if (part.kind != PanelPartKind::TrackCell || !IsPlayingDurationCell(part.item, part.column)) return 0;
	SetDurationCountsDown(!GetDurationCountsDown());
	UpdateItem(part.item);
	return 0;
}

// A double click on an album header plays the album from its first track.
void PlaylistView::ExecuteDefaultActionGroup(t_size base, t_size count) {
	if (count > 0) m_playlists->activeplaylist_execute_default_action(base);
}

// Rows moved, so the star preview may point at another track. A tag change moves no rows and keeps
// the preview, so a click that is still pausing it stays paused when the new rating arrives.
void PlaylistView::OnRowsMoved() {
	m_starHover.MoveTo(std::nullopt);
	// The playlist changed after any column move, so Ctrl+Z undoes the playlist again.
	m_columnUndo.clear();
	m_columnRedo.clear();
	OnPlaylistContentChanged();
}

void PlaylistView::OnPlaylistContentChanged() {
	m_tagsChanged.clear();
	m_groupFocus = SIZE_MAX;
	RebuildGroups();
	ReloadData();
}

// Builds the groups again for the changed tags. When every album, block and label row stays where it was, only what
// can show other text is drawn again: the changed tracks' rows, and the headers, label rows and cover text whose text
// changed (a total such as a play count, a renamed album). A boundary that moved, a label row that came or went, or a
// block that learned it has no art reloads every row, as any other change does.
void PlaylistView::ShowChangedTags() {
	if (m_tagsChanged.empty()) return;
	const std::vector<bool> changed = std::exchange(m_tagsChanged, {});
	if (!m_hWnd || changed.size() != GetItemCount() || changed.size() != m_groups.ItemCount()) {
		OnPlaylistContentChanged();
		return;
	}
	const GroupModel before = m_groups;
	const std::vector<std::vector<std::string>> valuesBefore = m_coverLineValues;
	const std::vector<std::vector<CoverLineLook>> looksBefore = m_coverLineLooks;
	const std::vector<bool> withoutArtBefore = m_blockWithoutArt;
	RebuildGroups();
	if (!m_groups.SameLayout(before) || m_blockWithoutArt != withoutArtBefore) {
		m_groupFocus = SIZE_MAX;
		ReloadData();
		return;
	}
	ClearGroupFocus();
	UpdateItems(pfc::bit_array_lambda([&](size_t item) { return item < changed.size() && changed[item]; }));
	const GroupModel::TextChanges texts = m_groups.TextsChangedFrom(before);
	const std::optional<PinnedHeader> pinned = FindPinnedHeader();
	for (const size_t album : texts.albums) {
		const size_t first = m_groups.AlbumAt(album).firstItem;
		UpdateGroupHeader2(first);
		if (pinned && pinned->firstItem == first) {
			const CRect client = GetClientRectHook();
			InvalidateRect(CRect(client.left, pinned->rect.top, client.right, pinned->rect.bottom), FALSE);
		}
	}
	for (const size_t item : texts.labelItems) UpdateItem(item);
	for (size_t block = 0; block < m_groups.BlockCount(); ++block) {
		if (m_coverLineValues[block] != valuesBefore[block] || m_coverLineLooks[block] != looksBefore[block]) {
			InvalidateBlockCell(block, kCoverColumn);
			InvalidateBlockCell(block, kInfoColumn);
		}
	}
}

// The block's whole place in the cover or the info column (RenderGroupOverlayColumn), where its cover or its cover text
// is drawn, also where pinned headers keep them in view.
void PlaylistView::InvalidateBlockCell(size_t block, size_t column) {
	const size_t first = m_groups.BlockAt(block).firstItem;
	const CRect cell = GetSubItemRect(first, column);
	if (cell.Width() <= 0) return;
	const int top = GetItemRect(first).top;
	InvalidateRect(CRect(cell.left, top, cell.right, top + BlockHeight(block)), FALSE);
}

// A cover finished loading for the file at path: the blocks on screen that show that file's cover. The stub image (an
// empty path) stands in for every file without a cover, so it can show in any block.
void PlaylistView::InvalidateCoversOf(const std::string& path) {
	size_t first = 0;
	size_t count = 0;
	if (!ShowsCovers() || m_groups.ItemCount() != GetItemCount() || !GetItemRangeAbs(GetVisibleRectAbs(), first, count) || count == 0) return;
	const size_t lastBlock = m_groups.BlockIndexOf(first + count - 1);
	metadb_handle_ptr track;
	for (size_t block = m_groups.BlockIndexOf(first); block <= lastBlock; ++block) {
		const bool shows = path.empty() || (m_playlists->activeplaylist_get_item_handle(track, m_groups.BlockAt(block).firstItem) && path == track->get_path());
		if (shows) InvalidateBlockCell(block, kCoverColumn);
	}
}

// A panel out of sight (behind another tab, in a minimised window) builds the groups when it is painted again, or when a
// row is focused or scrolled to before that.
LRESULT PlaylistView::OnTagsChanged(UINT, WPARAM, LPARAM, BOOL&) {
	if (IsWindowVisible() && !::IsIconic(::GetAncestor(m_hWnd, GA_ROOT))) ShowChangedTags();
	return 0;
}

// A paint can come before the posted message (UpdateWindow), and must not show the groups of the old tags.
LRESULT PlaylistView::OnPaintShowTags(UINT, WPARAM, LPARAM, BOOL& handled) {
	ShowChangedTags();
	handled = FALSE;
	return 0;
}

// An erase straight on the screen is dropped: one can come ahead of the paint, as when a scroll bar comes or goes, and
// would leave the list blank until then. The paint fills its own buffer with the background. An erase into any other DC
// goes on to the list control: the column header has the list fill the header's buffer this way (PaintHeaderBuffered).
LRESULT PlaylistView::OnEraseOnlyInPaint(UINT, WPARAM dc, LPARAM, BOOL& handled) {
	handled = ::WindowFromDC(reinterpret_cast<HDC>(dc)) == m_hWnd;
	return TRUE;
}

void PlaylistView::OnDestroy() {
	// The timing threads send frames to this window, so they stop before the window goes away.
	StopSmoothScroll();
	m_columnClock.Stop();
	m_effectClock.Stop();
	EndCoverLineFlow();
	SaveScrollPosition();
	LeavePlaylistColumns();
	ClaimEditContext(false);
	ClaimSelection(false);
	set_callback_flags(0);
	play_callback_reregister(0);
	SetMsgHandled(FALSE);
}

LRESULT PlaylistView::OnFocusChange(UINT message, WPARAM, LPARAM, BOOL& handled) {
	ClaimEditContext(message == WM_SETFOCUS);
	ClaimSelection(message == WM_SETFOCUS);
	handled = FALSE;
	return 0;
}

// The Edit menu and its shortcuts (Undo, Select all, Copy, Paste) act on the edit context
// of the focused panel. Without a context they stay disabled.
void PlaylistView::ClaimEditContext(bool claim) {
	auto manager = ui_edit_context_manager::get();
	if (m_editContext) {
		manager->unset_context(*m_editContext);
		m_editContext.reset();
	}
	if (claim) m_editContext = manager->set_context_active_playlist();
}

// The shared selection, as the SDK asks of a window with selectable items: taken with the focus, set to track
// the playlist selection, and let go with the focus (ui.h, ui_selection_holder).
void PlaylistView::ClaimSelection(bool claim) {
	m_selectionHolder.release();
	if (!claim) return;
	m_selectionHolder = ui_selection_manager::get()->acquire();
	m_selectionHolder->set_playlist_selection_tracking();
}

// User-defined keyboard shortcuts take priority over the built-in keys, except the undo of a column change.
LRESULT PlaylistView::OnShortcutKey(UINT, WPARAM key, LPARAM, BOOL& handled) {
	// Before the shortcuts, as one of them can be the playlist's undo on Ctrl+Z.
	if (RunColumnUndoKey(key)) return 0;
	handled = (keyboard_shortcut_manager::get()->on_keydown_auto_playlist(key) || RunEditKey(key) || RunPageKey(key) || RunRefreshKey(key)) ? TRUE : FALSE;
	return 0;
}

// F5 reads every cover again, for covers added or changed on disk.
bool PlaylistView::RunRefreshKey(WPARAM key) {
	if (key != VK_F5 || GetHotkeyModifierFlags() != 0) return false;
	ReloadAllCovers();
	return true;
}

// Page Up and Page Down move the focus by one window height in pixels.
// The base class moves by "rows that fit in the window", which assumes every row has the same
// height. Blocks make most rows taller, so that jumps several screens at once.
bool PlaylistView::RunPageKey(WPARAM key) {
	if (key != VK_PRIOR && key != VK_NEXT) return false;
	const t_size count = GetItemCount();
	if (count == 0) return true;

	t_size current = GetGroupFocus2();
	if (current == SIZE_MAX) current = GetFocusItem();
	if (current >= count) current = 0;

	const bool down = key == VK_NEXT;
	const int targetY = GetItemOffsetAbs(current) + (down ? GetVisibleHeight() : -GetVisibleHeight());
	t_size target = targetY <= 0 ? 0 : (std::min)(IndexFromPointAbs(targetY), count - 1);
	if (target == current) {
		if (down && current + 1 < count) ++target;
		if (!down && current > 0) --target;
	}
	MoveFocusWithModifiers(target);
	return true;
}

// Same rules as the base class uses for arrow keys: Ctrl moves the focus only,
// Shift extends the selection from its anchor, no modifier selects the one row.
void PlaylistView::MoveFocusWithModifiers(t_size index) {
	if (IsKeyPressed(VK_CONTROL)) {
		SetFocusItem(index);
	} else if (IsKeyPressed(VK_SHIFT)) {
		t_size anchor = m_selectionStart;
		if (anchor == SIZE_MAX) anchor = GetFocusItem();
		if (anchor == SIZE_MAX) anchor = index;
		const t_size first = (std::min)(anchor, index);
		SetSelection(pfc::bit_array_true(), pfc::bit_array_range(first, (std::max)(anchor, index) + 1 - first));
		SetFocusItem(index);
		m_selectionStart = anchor;
	} else {
		SetFocusItem(index);
		SetSelection(pfc::bit_array_true(), pfc::bit_array_one(index));
	}
}

// foobar2000 binds no shortcut to undo, copy, cut, or paste by default. A playlist view handles these keys itself.
bool PlaylistView::RunEditKey(WPARAM key) {
	if (GetHotkeyModifierFlags() != MOD_CONTROL) return false;
	switch (key) {
	case 'Z': m_playlists->activeplaylist_undo_restore(); return true;
	case 'Y': m_playlists->activeplaylist_redo_restore(); return true;
	case 'C': CopySelection(); return true;
	// Cut is greyed in the menu of a playlist that keeps its tracks, so the key does nothing there either.
	case 'X': if (ActivePlaylistAllows(playlist_lock::filter_remove)) { CopySelection(); RequestRemoveSelection(); } return true;
	case 'V': PasteClipboard(); return true;
	default: return false;
	}
}

void PlaylistView::CopySelection() {
	metadb_handle_list items;
	m_playlists->activeplaylist_get_selected_items(items);
	if (items.get_count() == 0) return;
	OleSetClipboard(ole_interaction::get()->create_dataobject(items).get_ptr());
}

// Pastes tracks that foobar2000 put on the clipboard. Files copied in Explorer are not handled yet.
void PlaylistView::PasteClipboard() {
	if (!ActivePlaylistAllows(playlist_lock::filter_add)) return;
	pfc::com_ptr_t<IDataObject> clipboard;
	if (FAILED(OleGetClipboard(clipboard.receive_ptr()))) return;
	metadb_handle_list items;
	if (FAILED(ole_interaction::get()->parse_dataobject_immediate(clipboard, items)) || items.get_count() == 0) return;
	const t_size insertAt = GetPasteTarget();
	m_playlists->activeplaylist_undo_backup();
	m_playlists->activeplaylist_clear_selection();
	m_playlists->activeplaylist_insert_items(insertAt, items, pfc::bit_array_true());
}

t_size PlaylistView::GetItemCount() const {
	return m_playlists->activeplaylist_get_item_count();
}

// Without the colour marks: the list control finds typed text, sizes columns and shows tooltips with this.
bool PlaylistView::GetSubItemText(t_size item, t_size subItem, pfc::string_base& out) const {
	if (!FormatCellText(item, subItem, out)) return false;
	if (HasColorMarks(out.c_str())) out = WithoutColorMarks(out.c_str()).c_str();
	return true;
}

bool PlaylistView::FormatCellText(t_size item, t_size subItem, pfc::string_base& out) const {
	if (subItem >= m_listColumns.size() || m_listColumns[subItem].script.is_empty()) return false;
	const ListColumn& column = m_listColumns[subItem];
	const bool countsDown = column.kind == ColumnKind::Duration && column.countdownScript.is_valid() && GetDurationCountsDown();
	m_playlists->activeplaylist_item_format_title(item, nullptr, out, countsDown ? column.countdownScript : column.script, nullptr, playback_control::display_level_all);
	return true;
}

t_size PlaylistView::GetFocusItem() const {
	if (m_groupFocus != SIZE_MAX) return SIZE_MAX;
	return m_playlists->activeplaylist_get_focus_item();
}

// The playlist sends no focus callback when its focus item stays the same,
// so the row is repainted here to show the focus mark again after a header had it.
void PlaylistView::SetFocusItem(t_size index) {
	ClearGroupFocus();
	m_selectionStart = index;
	m_playlists->activeplaylist_set_focus_item(index);
	if (index < GetItemCount()) UpdateItem(index);
}

void PlaylistView::SetGroupFocusByItem(t_size item) {
	const t_size rowFocus = GetFocusItem();
	ClearGroupFocus();
	m_groupFocus = item;
	if (rowFocus < GetItemCount()) UpdateItem(rowFocus);
	UpdateGroupHeader2(item);
	EnsureHeaderVisible2(item);
	OnFocusChangedGroup2(item);
}

size_t PlaylistView::GetGroupFocus2() const {
	return m_groupFocus < GetItemCount() ? m_groupFocus : SIZE_MAX;
}

void PlaylistView::ClearGroupFocus() {
	const size_t previous = m_groupFocus;
	m_groupFocus = SIZE_MAX;
	if (previous < GetItemCount()) UpdateGroupHeader2(previous);
}

bool PlaylistView::IsItemSelected(t_size index) const {
	return m_playlists->activeplaylist_is_item_selected(index);
}

void PlaylistView::SetSelection(pfc::bit_array const& affected, pfc::bit_array const& status) {
	if (SelectWithBand()) return;
	m_playlists->activeplaylist_set_selection(affected, status);
}

// A press the list control gets may start a selection box.
LRESULT PlaylistView::OnBandPress(UINT, WPARAM, LPARAM position, BOOL& handled) {
	handled = FALSE;
	m_band = SelectionBand{ PointClientToAbs(CPoint(position)) };
	return 0;
}

// The list control moves its box on a mouse move, and on a tick of its timer to the pointer, scrolling the list when the
// pointer is past an edge. Anything it selects on the way comes to SetSelection, which then selects with the box.
LRESULT PlaylistView::OnBandMove(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled) {
	if (!m_band || GetCapture() != m_hWnd) {
		handled = FALSE;
		return 0;
	}
	CPoint point(lParam);
	if (message == WM_TIMER && (!GetCursorPos(&point) || !ScreenToClient(&point))) point = CPoint();
	m_bandPoint = point;
	LRESULT result = 0;
	CListControlWithSelectionBase::ProcessWindowMessage(m_hWnd, message, wParam, lParam, result);
	m_bandPoint.reset();
	return result;
}

// Selects as the list control does with its box, but only the tracks the box touches (BandRows): without a key the
// box's tracks, with Shift the box's tracks added, with Ctrl a track the box took in or left turned over.
// False when no box is moving. A box holds the mouse; a drag of tracks hands it to Windows.
bool PlaylistView::SelectWithBand() {
	const std::optional<CPoint> point = std::exchange(m_bandPoint, std::nullopt);
	if (!point || !m_band || GetCapture() != m_hWnd) return false;
	const CPoint corner = PointClientToAbs(*point);
	CRect now(m_band->originAbs, corner);
	CRect before(m_band->originAbs, m_band->cornerAbs.value_or(m_band->originAbs));
	now.NormalizeRect();
	before.NormalizeRect();
	m_band->cornerAbs = corner;
	const RowRange rowsNow = BandRowsOf(now);
	const RowRange rowsBefore = BandRowsOf(before);
	const pfc::bit_array_range inNow(rowsNow.first, rowsNow.count);
	const pfc::bit_array_range inBefore(rowsBefore.first, rowsBefore.count);
	if (IsKeyPressed(VK_CONTROL)) {
		const pfc::bit_array_xor changed(inNow, inBefore);
		const size_t count = GetItemCount();
		pfc::bit_array_bittable selected(count);
		for (size_t item = changed.find_first(true, 0, count); item < count; item = changed.find_next(true, item, count)) selected.set(item, !IsItemSelected(item));
		m_playlists->activeplaylist_set_selection(changed, selected);
	} else if (IsKeyPressed(VK_SHIFT)) {
		m_playlists->activeplaylist_set_selection(pfc::bit_array_or(inNow, inBefore), inNow);
	} else {
		m_playlists->activeplaylist_set_selection(pfc::bit_array_true(), inNow);
	}
	return true;
}

RowRange PlaylistView::BandRowsOf(const CRect& boxAbs) const {
	RowRange found;
	if (!GetItemRangeAbs(boxAbs, found.first, found.count) || found.count == 0) return {};
	const CRect first = GetItemRectAbs(found.first);
	const CRect last = GetItemRectAbs(found.first + found.count - 1);
	return BandRows(boxAbs.top, boxAbs.bottom, found, { first.top, first.bottom }, { last.top, last.bottom });
}

void PlaylistView::ExecuteDefaultAction(t_size index) {
	m_playlists->activeplaylist_execute_default_action(index);
}

// Any change of order this view did not make itself (a drag, another sort, added or removed tracks)
// ends the order of the header click. Ctrl+Z arrives as a playlist switch (on_playlist_switch).
void PlaylistView::on_items_added(t_size, metadb_handle_list_cref, const bit_array&) {
	if (!m_sorting) ForgetHeaderSort();
	OnRowsMoved();
}

void PlaylistView::on_items_reordered(const t_size*, t_size) {
	if (!m_sorting) ForgetHeaderSort();
	OnRowsMoved();
}

// Measured here, while the rows are still there, for KeepTopRow after the removal.
void PlaylistView::on_items_removing(const bit_array&, t_size oldCount, t_size) {
	m_topBeforeRemoval.reset();
	if (!m_hWnd || oldCount == 0 || oldCount != GetItemCount()) return;
	m_topBeforeRemoval = CurrentTopRow();
}

void PlaylistView::on_items_removed(const bit_array& removed, t_size oldCount, t_size) {
	if (!m_sorting) ForgetHeaderSort();
	OnRowsMoved();
	if (const std::optional<TopRow> before = std::exchange(m_topBeforeRemoval, std::nullopt)) KeepTopRow(*before, removed, oldCount);
}

// After rows were removed the view keeps what was in it: the row that was at the top stays where it was.
// When that row went too, the first remaining row after it comes to the top with its album header, or the top of the
// playlist when nothing after it remains. The list control only clamps the old position: when a library viewer narrows
// its playlist to an album, by removing the other tracks, that would show the end of the album.
void PlaylistView::KeepTopRow(const TopRow& before, const bit_array& removed, size_t oldCount) {
	if (!m_hWnd || GetItemCount() == 0) return;
	size_t removedBefore = 0;
	for (size_t row = 0; row < before.row && row < oldCount; ++row) if (removed[row]) ++removedBefore;
	if (!removed[before.row]) {
		const size_t row = before.row - removedBefore;
		MoveViewOrigin(CPoint(GetViewOrigin().x, GetItemOffsetAbs(row) - before.offset));
		return;
	}
	size_t next = before.row;
	while (next < oldCount && removed[next]) {
		++removedBefore;
		++next;
	}
	if (next >= oldCount) {
		MoveViewOrigin(CPoint(GetViewOrigin().x, 0));
		return;
	}
	const size_t row = next - removedBefore;
	int top = GetItemOffsetAbs(row);
	if (row == 0 || GetItemGroup(row) != GetItemGroup(row - 1)) top -= GetGroupHeaderHeight();
	MoveViewOrigin(CPoint(GetViewOrigin().x, top));
}

void PlaylistView::on_items_selection_change(const bit_array& affected, const bit_array& state) {
	UpdateItems(affected);
	OnSelectionChanged(affected, state);
}

// Changed tags are shown first: they can move rows, and the focused row is scrolled to where it is now.
void PlaylistView::on_item_focus_change(t_size from, t_size to) {
	ShowChangedTags();
	ClearGroupFocus();
	const t_size count = GetItemCount();
	if (from < count) UpdateItem(from);
	if (to < count) {
		UpdateItem(to);
		EnsureItemVisible(to);
	}
	OnFocusChanged(from, to);
}

// A tag edit can change an album name, which moves group boundaries. A play counter or a tagger sends one change after
// another, and the groups are built once for the run (ShowChangedTags).
void PlaylistView::on_items_modified(const bit_array& mask) {
	const size_t count = GetItemCount();
	if (!m_hWnd || count != m_groups.ItemCount()) {
		OnPlaylistContentChanged();
		return;
	}
	const bool posted = !m_tagsChanged.empty();
	m_tagsChanged.resize(count, false);
	mask.for_each(true, 0, count, [&](size_t item) { m_tagsChanged[item] = true; });
	if (!posted) PostMessage(kTagsChangedMessage);
}

// Playback changes only what the tracks' own cells show (the time played): headers, labels and cover text are formatted
// without playback fields (FormatShown).
void PlaylistView::on_items_modified_fromplayback(const bit_array& mask, play_control::t_display_level) {
	InvalidateTrackRows(mask);
}

void PlaylistView::on_items_replaced(const bit_array&, const pfc::list_base_const_t<playlist_callback::t_on_items_replaced_entry>&) {
	OnPlaylistContentChanged();
}

void PlaylistView::on_item_ensure_visible(t_size index) {
	ShowChangedTags();
	EnsureItemVisible(index);
}

// The view still shows the old playlist's rows here, so its scroll position is saved first.
// Undo and redo also arrive here, and they end the order of a header click as well.
void PlaylistView::on_playlist_switch() {
	EndCoverLineFlow();
	ForgetHeaderSort();
	SaveScrollPosition();
	LeavePlaylistColumns();
	m_selectionStart = SIZE_MAX;
	ApplyPlaylistPreset();
	EnterPlaylistColumns();
	OnRowsMoved();
	RestoreScrollPosition();
	ShowGroupsPagePlaylists();
}
