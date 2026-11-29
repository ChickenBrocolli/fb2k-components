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

// The window scrolls by moving its pixels, which moves the pinned header and the covers with the rows.
// They are drawn again in their place.
void PlaylistView::OnViewOriginChange(CPoint delta) {
	__super::OnViewOriginChange(delta);
	// Any other move (scroll bar, keys, a jump to the playing track, another playlist) ends a wheel animation where it is.
	if (!m_animatingWheel && m_smoothScroll && m_smoothScroll->IsAnimating()) m_smoothScroll->AbandonAnimation();
	if (!m_settings.pinHeaders || delta.y == 0 || !m_hWnd) return;
	const CRect client = GetClientRectHook();
	CRect band = client;
	band.bottom = (std::min)(client.bottom, client.top + GetGroupHeaderHeight() + std::abs(delta.y));
	InvalidateRect(band, FALSE);
	if (GetItemCount() == 0 || GetColumnCount() < kFirstTrackColumn) return;
	for (size_t column = 0; column < kFirstTrackColumn; ++column) {
		const CRect cell = GetSubItemRect(0, column);
		InvalidateRect(CRect(cell.left, client.top, cell.right, client.bottom), FALSE);
	}
}

// With pinned headers the top of the view is covered by a header, so a row brought into view
// (by the arrow keys, a search, or the playing track) asks for that much room above it.
void PlaylistView::EnsureVisibleRectAbs(const CRect& rect) {
	if (!m_settings.pinHeaders || m_ungrouped) {
		__super::EnsureVisibleRectAbs(rect);
		return;
	}
	CRect withRoom = rect;
	withRoom.top -= GetGroupHeaderHeight();
	__super::EnsureVisibleRectAbs(withRoom);
}

// The wheel without Ctrl or Shift, while smooth scrolling is on, starts or extends an animation (smooth_scroll.h).
// A precision touchpad, a held mouse button (a drag), and a list that does not scroll go on to the list control.
LRESULT PlaylistView::OnSmoothWheel(UINT, WPARAM wheel, LPARAM point, BOOL& handled) {
	handled = FALSE;
	if (!m_settings.smoothScroll) return 0;
	const WORD keys = GET_KEYSTATE_WPARAM(wheel);
	if ((keys & (MK_SHIFT | MK_CONTROL | MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)) != 0) return 0;
	const CRect client = GetClientRectHook();
	if (client.Height() >= GetViewAreaRectAbs().Height()) return 0;
	if (!m_smoothScroll) {
		m_smoothScroll.emplace(m_hWnd, kSmoothScrollMessage, kSmoothScrollTimer,
			[this] { return static_cast<int>(GetViewOrigin().y); },
			[this](int position) { return static_cast<int>(ClipViewOrigin(CPoint(GetViewOrigin().x, position)).y); },
			[this](int position) {
				pfc::vartoggle_t<bool> moving(m_animatingWheel, true);
				MoveViewOrigin(CPoint(GetViewOrigin().x, position));
				// The list control shifts the old pixels and leaves the uncovered rows erased, to be painted before
				// its next move. That is a frame later here, so they would show as a blank band for a whole frame.
				// They are painted now, within this frame.
				UpdateWindow();
			});
	}
	const int wheelDelta = GET_WHEEL_DELTA_WPARAM(wheel);
	if (!m_smoothScroll->ShouldAnimateWheel(wheelDelta)) {
		// A touchpad's many small messages already move smoothly. With smooth scrolling on, the list control would
		// add its own 50 ms glide to each one, and it waits out that glide every time: the view falls behind the
		// fingers and the animation frames wait too. So the list control scrolls this message without it.
		pfc::vartoggle_t<bool> plain(m_plainWheel, true);
		LRESULT result = 0;
		CListControlWithSelectionBase::ProcessWindowMessage(m_hWnd, WM_MOUSEWHEEL, wheel, point, result);
		handled = TRUE;
		return result;
	}
	UINT lines = 3;
	SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
	m_smoothScroll->DeltaScroll(smooth_scroll::WheelPixels(wheelDelta, lines, GetItemHeight(), client.Height()), LiveInertiaParams());
	handled = TRUE;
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
// With smooth scrolling off the list control scrolls as it always has.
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
	const double now = NowMs();
	if (!m_dropScrollTickMs) {
		m_dropScrollFrameMs = now;
		m_dropScrollSpeed = 0;
		m_dropScrollCarry = 0;
		m_dropScrollSpeedX = 0;
		m_dropScrollCarryX = 0;
		m_dropScrollEdge = 0;
	}
	m_dropScrollTickMs = now;
	StartEffectClock();
	return 0;
}

// One frame of drop scrolling. The edge zones are the list control's: two rows deep, at most a quarter of the panel,
// at the top and bottom and, when the columns run past the panel, at the left and right.
// With pinned headers the top zone starts under the pinned header, where the rows show. False once the drag is over.
bool PlaylistView::StepDropScroll(double nowMs) {
	// The timer stops a little after the drag; the released button tells at once, so the view does not glide on after a drop.
	if (!MouseButtonDown() || nowMs - *m_dropScrollTickMs > 100) {
		m_dropScrollTickMs.reset();
		return false;
	}
	const double elapsed = (std::min)(nowMs - m_dropScrollFrameMs, 50.0);
	m_dropScrollFrameMs = nowMs;
	CPoint pointer;
	const CRect panel = GetClientRectHook();
	CRect client = panel;
	if (!GetCursorPos(&pointer) || !ScreenToClient(&pointer)) return true;
	if (const std::optional<PinnedHeader> pinned = FindPinnedHeader()) client.top = (std::max)(client.top, pinned->rect.bottom);
	const int zone = (std::min)(GetItemHeight() * 2, client.Height() / 4);
	double target = 0;
	if (pointer.x >= client.left && pointer.x < client.right) {
		// Over the pinned header counts as the far end of the top zone.
		if (pointer.y >= panel.top && pointer.y < client.top + zone) target = -smooth_scroll::DropScrollSpeedPxPerMs(client.top + zone - pointer.y, zone, m_dpi.cy);
		else if (pointer.y >= client.bottom - zone && pointer.y < client.bottom) target = smooth_scroll::DropScrollSpeedPxPerMs(pointer.y - (client.bottom - zone), zone, m_dpi.cy);
	}
	const int edge = target < 0 ? -1 : target > 0 ? 1 : 0;
	if (edge != m_dropScrollEdge) {
		m_dropScrollEdge = edge;
		m_dropScrollEdgeSinceMs = nowMs;
	}
	target *= smooth_scroll::DropScrollAcceleration(nowMs - m_dropScrollEdgeSinceMs);
	m_dropScrollSpeed = smooth_scroll::EaseDropScrollSpeed(m_dropScrollSpeed, target, elapsed);
	if (target == 0 && std::abs(m_dropScrollSpeed) < 0.01) m_dropScrollSpeed = 0;
	m_dropScrollCarry += m_dropScrollSpeed * elapsed;

	const int zoneX = (std::min)(GetItemHeight() * 2, client.Width() / 4);
	double targetX = 0;
	if (pointer.y >= panel.top && pointer.y < client.bottom) {
		if (pointer.x >= client.left && pointer.x < client.left + zoneX) targetX = -smooth_scroll::DropScrollSpeedPxPerMs(client.left + zoneX - pointer.x, zoneX, m_dpi.cx);
		else if (pointer.x >= client.right - zoneX && pointer.x < client.right) targetX = smooth_scroll::DropScrollSpeedPxPerMs(pointer.x - (client.right - zoneX), zoneX, m_dpi.cx);
	}
	m_dropScrollSpeedX = smooth_scroll::EaseDropScrollSpeed(m_dropScrollSpeedX, targetX, elapsed);
	if (targetX == 0 && std::abs(m_dropScrollSpeedX) < 0.01) m_dropScrollSpeedX = 0;
	m_dropScrollCarryX += m_dropScrollSpeedX * elapsed;

	const CPoint step(static_cast<int>(m_dropScrollCarryX), static_cast<int>(m_dropScrollCarry));
	if (step != CPoint(0, 0)) {
		m_dropScrollCarryX -= step.x;
		m_dropScrollCarry -= step.y;
		MoveViewOriginDelta(step);
	}
	return true;
}

void PlaylistView::StopSmoothScroll() {
	m_smoothScroll.reset();
}
