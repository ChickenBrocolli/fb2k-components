#include "stdafx.h"

#include "view/playlist_view_internal.h"

// The top of the view, in pixels from the top of the list, is kept with the playlist the view showed.
void PlaylistView::SaveScrollPosition() {
	if (!m_settings.scrollPerPlaylist || m_shownPlaylist == pfc::guid_null || !m_hWnd) return;
	auto playlists = playlist_manager_v5::get();
	const t_size playlist = playlists->find_playlist_by_guid(m_shownPlaylist);
	if (playlist == pfc_infinite) return;
	playlists->playlist_set_property_int(playlist, guid_playlist_scroll, static_cast<t_int32>(GetViewOrigin().y));
}

// Shows the active playlist where it was left. Without a saved place the focused track is brought into view.
void PlaylistView::RestoreScrollPosition() {
	auto playlists = playlist_manager_v5::get();
	const t_size playlist = playlists->get_active_playlist();
	m_shownPlaylist = playlist == pfc_infinite ? pfc::guid_null : playlists->playlist_get_guid(playlist);
	t_int32 top = 0;
	if (m_settings.scrollPerPlaylist && playlist != pfc_infinite && playlists->playlist_get_property_int(playlist, guid_playlist_scroll, top)) {
		MoveViewOrigin(CPoint(GetViewOrigin().x, top));
		return;
	}
	const t_size focus = GetFocusItem();
	if (focus < GetItemCount()) EnsureItemVisible(focus);
}

bool PlaylistView::FixedOverlayPresent() {
	if (!m_settings.pinHeaders || !ShowsGroups()) return false;
	// The list control drew what was left to draw before it moved (UpdateWindow). Unless something asked for drawing
	// since (a change of layout as it laid out the rows near the new place), the window shows the view before the move.
	// Tags changed and not shown yet would change the groups at the next paint.
	m_shiftPixelsNext = IsWindowVisible() && !GetUpdateRect(nullptr) && m_tagsChanged.empty() && !ListHandlingResize();
	return true;
}

void PlaylistView::OnViewOriginChange(CPoint delta) {
	__super::OnViewOriginChange(delta);
	// The list control moves the pixels, but header lines and label rows end at the window's side, not where the columns do
	// (SplitHeaderLine).
	if (delta.x != 0 && m_hWnd) Invalidate();
	if (std::exchange(m_shiftPixelsNext, false) && delta.x == 0 && m_hWnd) {
		ShiftAroundStillParts(-delta.y);
	} else {
		// The list control moved the pixels of fading covers too; their next frame draws them where they went.
		m_fadingCovers.ViewMoved(delta.x, delta.y);
	}
	// Any other move (scroll bar, keys, a jump to the playing track, another playlist) ends a wheel animation where it is.
	if (!m_animatingWheel && m_smoothScroll && m_smoothScroll->IsAnimating()) m_smoothScroll->AbandonAnimation();
	if (delta.y != 0 && m_hWnd) PlaceDropMarkAgain();
	if (delta != CPoint(0, 0)) EndCoverLineFlow();
}

std::vector<StillPart> PlaylistView::StillPartsOfMove(int shift) const {
	std::vector<StillPart> parts;
	const CRect client = GetClientRectHook();
	// The band RenderOverlay2 fills, across the whole window.
	const auto band = [&](const std::optional<PinnedHeader>& pinned) {
		if (!pinned) return ViewBox{};
		return ViewBox{ client.left, (std::max)(static_cast<int>(pinned->rect.top), static_cast<int>(client.top)), client.right, pinned->rect.bottom };
	};
	const std::optional<PinnedHeader> before = FindPinnedHeader(-shift);
	const std::optional<PinnedHeader> after = FindPinnedHeader();
	parts.push_back({ band(before), band(after), before && after && before->firstItem == after->firstItem });

	// A cover and its text stay below the pinned header while their block's rows scroll, until the end of the block
	// pushes them up (CoverBlockContentRect). Any block in view before or after the move may have done either.
	CRect seen = GetVisibleRectAbs();
	seen.top += (std::min)(shift, 0);
	seen.bottom += (std::max)(shift, 0);
	size_t first = 0;
	size_t count = 0;
	if (GetColumnCount() < kFirstTrackColumn || m_groups.ItemCount() != GetItemCount() || !GetItemRangeAbs(seen, first, count) || count == 0) return parts;
	const size_t lastBlock = m_groups.BlockIndexOf(first + count - 1);
	for (size_t block = m_groups.BlockIndexOf(first); block <= lastBlock; ++block) {
		const size_t item = m_groups.BlockAt(block).firstItem;
		const int top = GetItemRect(item).top;
		for (const size_t column : { kCoverColumn, kInfoColumn }) {
			const CRect cell = GetSubItemRect(item, column);
			if (cell.Width() <= 0) continue;
			const CRect now(cell.left, top, cell.right, top + BlockHeight(block));
			const CRect content = CoverBlockContentRect(block, now);
			const CRect contentBefore = CoverBlockContentRect(block, now - CPoint(0, shift));
			if (content.top - contentBefore.top == shift) continue;
			parts.push_back({ ViewBox{ contentBefore.left, contentBefore.top, contentBefore.right, contentBefore.bottom },
				ViewBox{ content.left, content.top, content.right, content.bottom }, true });
		}
	}
	return parts;
}

// The view moved by shift (down on the window, up is negative) and the window still shows it as it was. The parts that
// did not move with the rows keep their pixels or are drawn anew, and the rest is shifted around them
// (PlanPinnedScroll). Everything new is drawn off the window first and then copied on right after the shift, so no
// moment of the window shows the rows moved and the header not yet, or the uncovered rows still empty.
void PlaylistView::ShiftAroundStillParts(int shift) {
	// The list control asked for the whole view to be drawn again (FixedOverlayPresent).
	ValidateRect(nullptr);
	const CRect client = GetClientRectHook();
	const std::vector<StillPart> parts = StillPartsOfMove(shift);
	// The drop line and a selection band are drawn over the pinned header and the covers and move with the rows.
	const bool overStill = GetDropMark() != SIZE_MAX || m_dropLineDrawnAbs.has_value() || GetCapture() == m_hWnd;
	const PinnedScrollPlan plan = PlanPinnedScroll(ViewBox{ client.left, client.top, client.right, client.bottom }, shift, parts, overStill);

	// A cover that stayed fades on where it is. The first part is the pinned header, which has no fading place of its own.
	std::vector<EffectRect> still;
	for (size_t i = 1; i < parts.size(); ++i) {
		const ViewBox& box = parts[i].after;
		if (parts[i].Unchanged()) still.push_back({ box.left, box.top, box.right, box.bottom });
	}
	m_fadingCovers.ViewMoved(0, -shift, still);
	if (plan.drawAll) {
		Invalidate();
		return;
	}

	CClientDC window(m_hWnd);
	std::vector<std::unique_ptr<CMemoryDC>> drawn;
	for (const ViewBox& box : plan.draws) {
		const CRect rect(box.left, box.top, box.right, box.bottom);
		CMemoryDC& memory = *drawn.emplace_back(std::make_unique<CMemoryDC>(window.m_hDC, rect));
		RenderBackground(memory.m_hDC, rect);
		RenderRect(rect, memory.m_hDC);
	}
	for (const ViewBox& box : plan.shifts) {
		const CRect rect(box.left, box.top, box.right, box.bottom);
		ScrollWindowEx(0, shift, rect, rect, nullptr, nullptr, SW_INVALIDATE);
	}
	// Each copies itself onto the window as it goes.
	drawn.clear();
	for (const ViewBox& box : plan.draws) ValidateRect(CRect(box.left, box.top, box.right, box.bottom));
}

// During a drag the list scrolls under a resting pointer near its top or bottom edge, and Windows asks the drop target
// again only when the pointer moves. The line is placed again here, so it shows where a release now goes: the release
// asks the same DropAt at the same point. A panel's drag may show no line now, where it would change nothing, and one
// after the move. A panel the pointer is not on gets none: Windows would not tell it to take the line away.
void PlaylistView::PlaceDropMarkAgain() {
	const std::optional<PanelDrag>& running = RunningPanelDrag();
	if (GetDropMark() == SIZE_MAX && !(running && running->drag.playlist == ActivePlaylistKey())) return;
	CPoint point;
	if (!GetCursorPos(&point) || !ShowsAt(m_hWnd, point) || !ScreenToClient(&point) || !GetClientRectHook().PtInRect(point)) return;
	SetDropMark(InsertIndexFromPoint(point), false);
}

// With pinned headers the top of the view is covered by a header, so a row brought into view
// (by the arrow keys, a search, or the playing track) asks for that much room above it.
void PlaylistView::EnsureVisibleRectAbs(const CRect& rect) {
	if (!m_settings.pinHeaders || !ShowsGroups()) {
		__super::EnsureVisibleRectAbs(rect);
		return;
	}
	CRect withRoom = rect;
	withRoom.top -= GetGroupHeaderHeight();
	__super::EnsureVisibleRectAbs(withRoom);
}

// The wheel without Ctrl or Shift, while smooth scrolling is on, starts or extends an animation (smooth_scroll.h).
// A precision touchpad, a held mouse button (a drag), and a list that does not scroll go on to the list control.
LRESULT PlaylistView::OnSmoothWheel(UINT, WPARAM wheel, LPARAM, BOOL& handled) {
	handled = FALSE;
	if (!m_settings.smoothScroll) return 0;
	const WORD keys = GET_KEYSTATE_WPARAM(wheel);
	if ((keys & (MK_SHIFT | MK_CONTROL | MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)) != 0) return 0;
	const CRect client = GetClientRectHook();
	if (client.Height() >= GetViewAreaRectAbs().Height()) return 0;
	if (!m_smoothScroll) {
		m_smoothScroll.emplace(m_hWnd, kSmoothScrollMessage, kSmoothScrollTimer,
			[this] { return static_cast<int>(GetViewOrigin().y); },
			[this](int position) {
				pfc::vartoggle_t<bool> moving(m_animatingWheel, true);
				MoveViewOrigin(CPoint(GetViewOrigin().x, position));
				// The list control shifts the old pixels and leaves the uncovered rows to be painted before its next
				// move. That is a frame later here, so they would show what was there before for a whole frame.
				// They are painted now, within this frame.
				UpdateWindow();
			});
	}
	const int wheelDelta = GET_WHEEL_DELTA_WPARAM(wheel);
	// A touchpad's many small messages already move smoothly: the list control scrolls each one as it comes.
	if (!m_smoothScroll->ShouldAnimateWheel(wheelDelta)) return 0;
	UINT lines = 3;
	SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
	m_smoothScroll->DeltaScroll(smooth_scroll::WheelPixels(wheelDelta, lines, GetItemHeight(), client.Height()), LiveInertiaParams());
	handled = TRUE;
	return 0;
}

// A mouse button pressed on the panel stops the wheel animation where it is, so the press acts on the row that is under
// the pointer as it is pressed, and the view does not slide on under it. The press goes on as usual.
LRESULT PlaylistView::OnPressStopsWheel(UINT, WPARAM, LPARAM, BOOL& handled) {
	handled = FALSE;
	if (m_smoothScroll) m_smoothScroll->AbandonAnimation();
	return 0;
}

LRESULT PlaylistView::OnSmoothScrollFrame(UINT, WPARAM, LPARAM, BOOL&) {
	if (m_smoothScroll) m_smoothScroll->OnMessage();
	return 0;
}

LRESULT PlaylistView::OnSmoothScrollTimer(UINT, WPARAM timer, LPARAM, BOOL& handled) {
	if (timer != kSmoothScrollTimer) {
		handled = FALSE;
		return 0;
	}
	if (m_smoothScroll) m_smoothScroll->OnTimer();
	else KillTimer(kSmoothScrollTimer);
	return 0;
}

// The list control scrolls by itself while something is dragged near the top or bottom edge, a step on each tick of
// its timer. With smooth scrolling on the panel takes that over and moves every frame (StepDropScroll), and the ticks
// only tell it that the drag still goes on: the list control stops its timer when the drag leaves or ends.
constexpr UINT_PTR kListDropScrollTimer = 0x35bb25af;  // libPPUI's TDDScrollControl::KTimerID

namespace {

// The physical buttons, so a drag with the buttons swapped counts too.
bool MouseButtonDown() {
	return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 || (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
}

} // namespace

// A drag that holds no mouse button, as a pen or touch drag may, is left to the list control: StepDropScroll would
// take the free buttons for the end of the drag and not move at all.
LRESULT PlaylistView::OnDropScrollTimer(UINT, WPARAM timer, LPARAM, BOOL& handled) {
	if (timer != kListDropScrollTimer || !m_settings.smoothScroll || !MouseButtonDown()) {
		handled = FALSE;
		return 0;
	}
	m_dropScroll.Tick(NowMs());
	StartEffectClock();
	return 0;
}

// One frame of drop scrolling (DropScroll). False once the drag is over.
bool PlaylistView::StepDropScroll(double nowMs) {
	// The timer stops a little after the drag; the released button tells at once, so the view does not glide on after a drop.
	if (!MouseButtonDown() || m_dropScroll.TicksStopped(nowMs)) {
		m_dropScroll.Stop();
		return false;
	}
	std::optional<DropScroll::Point> pointer;
	if (CPoint at; GetCursorPos(&at) && ScreenToClient(&at)) pointer = { at.x, at.y };
	const CRect client = GetClientRectHook();
	int rowsTop = client.top;
	if (const std::optional<PinnedHeader> pinned = FindPinnedHeader()) rowsTop = (std::max)(rowsTop, static_cast<int>(pinned->rect.bottom));
	const DropScroll::Point step = m_dropScroll.Frame(nowMs, pointer, { client.left, client.top, client.right, client.bottom, rowsTop, GetItemHeight(), m_dpi.cx, m_dpi.cy });
	if (step != DropScroll::Point{}) MoveViewOriginDelta(CPoint(step.x, step.y));
	return true;
}

void PlaylistView::StopSmoothScroll() {
	m_smoothScroll.reset();
}
