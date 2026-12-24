#include "stdafx.h"

#include <uxtheme.h>

#include <libPPUI/DarkMode.h>
#include <libPPUI/wtl-pp.h>

#include "controls/canvas_pane.h"

#pragma comment(lib, "uxtheme.lib")

// The tooltip is Windows' tooltip control in its tracking form: the pane finds the part under the mouse and says when and
// where its tip shows (UpdateTip). The control's own tools have no order where they overlap, so a chip's tip would show
// over the chip's ×, which has none; and tips would show in the part kept out of view (CanvasHidden).
TOOLINFO CanvasPane::TipTool() const {
	TOOLINFO tool = { sizeof(tool) };
	tool.uFlags = TTF_TRACK | TTF_ABSOLUTE | TTF_TRANSPARENT;
	tool.hwnd = m_hWnd;
	tool.uId = kTipTool;
	return tool;
}

void CanvasPane::SetTipLook(const TipLook& look) {
	m_tipLook = look;
	if (!m_hWnd) return;
	if (!m_tip.m_hWnd) {
		m_tip.Create(GetAncestor(m_hWnd, GA_ROOT), nullptr, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, WS_EX_TOPMOST | WS_EX_TRANSPARENT);
		TOOLINFO tool = TipTool();
		tool.lpszText = const_cast<LPWSTR>(L"");
		m_tip.AddTool(&tool);
	}
	DarkMode::ApplyDarkThemeCtrl(m_tip, look.dark);
}

// The tooltip is a popup of the top window: when that window goes, Windows destroys the tooltip before this pane. When the
// pane alone goes, the tooltip goes here.
void CanvasPane::OnDestroy() {
	if (m_tip.IsWindow()) m_tip.DestroyWindow();
	m_tip.m_hWnd = nullptr;
	SetMsgHandled(FALSE);
}

int CanvasPane::TipWaitMs() const {
	return m_tip.GetDelayTime(TTDT_INITIAL);
}

// Under anchor (screen coordinates), or above it where the screen ends below.
void CanvasPane::ShowTip(const std::wstring& text, const CRect& anchor) {
	m_tipText = text;
	m_tipAnchor = anchor;
	MONITORINFO monitor = { sizeof(monitor) };
	GetMonitorInfo(MonitorFromRect(anchor, MONITOR_DEFAULTTONEAREST), &monitor);
	const CRect work(monitor.rcWork);
	// The control breaks lines at \r\n once it has a greatest width; then only a line wider than the screen wraps.
	m_tip.SetMaxTipWidth(work.Width());
	std::wstring lines;
	for (const wchar_t c : text) {
		if (c == L'\n') lines += L"\r\n";
		else lines += c;
	}
	TOOLINFO tool = TipTool();
	tool.lpszText = lines.data();
	m_tip.UpdateTipText(&tool);
	const CPoint under(anchor.left, anchor.bottom + m_tipLook->gap);
	m_tip.TrackPosition(under.x, under.y);
	m_tip.TrackActivate(&tool, TRUE);
	// The control measures the tip only as it shows it, so the size is asked now. Where the screen ends below or to the
	// right, the tip moves into it.
	const CSize size = m_tip.GetBubbleSize(&tool);
	CPoint at = under;
	if (at.x + size.cx > work.right) at.x = (std::max)(static_cast<int>(work.left), static_cast<int>(work.right - size.cx));
	if (at.y + size.cy > work.bottom) at.y = anchor.top - m_tipLook->gap - size.cy;
	if (at != under) m_tip.TrackPosition(at.x, at.y);
	m_tipWait.Shown();
}

void CanvasPane::Create(HWND parent, Owner* owner, bool visible) {
	m_owner = owner;
	CRect place(0, 0, 10, 10);
	// A control parent, so Tab goes through the edit boxes on the content. Clipped by its siblings, so a pane over another
	// (the editor under "Sort order") stays on top when the one below paints.
	CWindowImpl<CanvasPane>::Create(parent, place, nullptr, WS_CHILD | (visible ? WS_VISIBLE : 0) | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, WS_EX_CONTROLPARENT);
	// A multi-line edit box asks its parent for the next control on Tab, taking the pane for the dialog.
	BounceNextDlgCtl(m_hWnd, GetAncestor(m_hWnd, GA_ROOT));
}

void CanvasPane::HideTip() {
	if (!m_tipText.empty()) {
		TOOLINFO tool = TipTool();
		m_tip.TrackActivate(&tool, FALSE);
	}
	m_tipText.clear();
	m_tipWait.Gone(static_cast<double>(GetTickCount64()));
	if (!m_waitingTip.empty() && m_hWnd) KillTimer(kTipTimer);
	m_waitingTip.clear();
}

void CanvasPane::OnTimer(UINT_PTR timer) {
	if (timer != kTipTimer) {
		if (m_owner) m_owner->CanvasTimer(*this, timer);
		return;
	}
	KillTimer(kTipTimer);
	if (m_waitingTip.empty()) return;
	const std::wstring text = m_waitingTip;
	m_waitingTip.clear();
	ShowTip(text, m_waitingAnchor);
}

void CanvasPane::UpdateTip(TipCause cause) {
	if (!m_hWnd || !m_tip.m_hWnd) return;
	// A press holds the mouse until its release, in this pane or another: a field dragged out of the palette lays the
	// editor under it out again.
	if (::GetCapture()) {
		HideTip();
		return;
	}
	CPoint point;
	GetCursorPos(&point);
	CPoint client = point;
	ScreenToClient(&client);
	CRect clientRect;
	GetClientRect(clientRect);
	const bool inside = clientRect.PtInRect(client) && WindowFromPoint(point) == m_hWnd;
	const SceneHit* hit = inside ? HitAt(ToContent(client)) : nullptr;
	if (!hit || hit->tip.empty()) {
		HideTip();
		return;
	}
	CRect anchor = hit->rect;
	anchor.OffsetRect(0, -m_scrollTop);
	ClientToScreen(anchor);
	if (hit->tip == m_tipText && anchor == m_tipAnchor) return;
	if (hit->tip == m_waitingTip && anchor == m_waitingAnchor) return;
	if (cause == TipCause::Layout) {
		HideTip();
		return;
	}
	if (hit->tipDelayed) {
		// Waits as long as Windows' tooltips do; right after another tip it shows at once (TipWait).
		HideTip();
		if (m_tipWait.AtOnce(static_cast<double>(GetTickCount64()), TipWaitMs())) {
			ShowTip(hit->tip, anchor);
			return;
		}
		m_waitingTip = hit->tip;
		m_waitingAnchor = anchor;
		SetTimer(kTipTimer, TipWaitMs());
		return;
	}
	if (!m_waitingTip.empty()) {
		KillTimer(kTipTimer);
		m_waitingTip.clear();
	}
	ShowTip(hit->tip, anchor);
}

void CanvasPane::Compose() {
	if (!m_hWnd || !m_owner || m_composing) return;
	pfc::vartoggle_t<bool> composing(m_composing, true);
	CRect client;
	GetClientRect(client);
	// Measured on a memory DC, as the painting draws on one.
	CClientDC window(m_hWnd);
	CDC dc;
	dc.CreateCompatibleDC(window);
	m_scene.Clear();
	m_contentHeight = m_owner->ComposeCanvas(*this, m_scene, dc.m_hDC, client.Width());
	ClampScroll();
	m_owner->CanvasPlaced(*this);
	UpdateTip(TipCause::Layout);
}

void CanvasPane::Relayout() {
	Compose();
	if (m_hWnd) Invalidate();
}

void CanvasPane::ClampScroll() {
	m_scrollTop = (std::max)(0, (std::min)(m_scrollTop, m_contentHeight - ClientHeight()));
}

namespace {
int BarWidth(int pixels) {
	CClientDC screen(nullptr);
	return MulDiv(pixels, screen.GetDeviceCaps(LOGPIXELSX), 96);
}
} // namespace

int CanvasPane::ThumbWidth() const {
	return BarWidth(m_thumbHot || m_thumbDrag ? 8 : 5);
}

int CanvasPane::BarSpace() {
	return BarWidth(5) + kBarInset;
}

CRect CanvasPane::ThumbRect() const {
	CRect client;
	GetClientRect(client);
	if (m_contentHeight <= client.Height() || client.Height() <= 0) return CRect();
	const int length = (std::max)(client.Height() * client.Height() / m_contentHeight, 24);
	const int travel = client.Height() - length;
	const int top = travel * m_scrollTop / (std::max)(m_contentHeight - client.Height(), 1);
	const int width = ThumbWidth();
	return CRect(client.right - width - kBarInset, top, client.right - kBarInset, top + length);
}

void CanvasPane::ScrollTo(int top) {
	CRect client;
	GetClientRect(client);
	top = (std::max)(0, (std::min)(top, m_contentHeight - client.Height()));
	if (top == m_scrollTop) return;
	m_scrollTop = top;
	if (m_owner) m_owner->CanvasPlaced(*this);
	UpdateTip(TipCause::Mouse);
	Invalidate();
}

void CanvasPane::ScrollToShow(const CRect& rect) {
	CRect client;
	GetClientRect(client);
	if (rect.top < m_scrollTop) ScrollTo(rect.top);
	else if (rect.bottom > m_scrollTop + client.Height()) ScrollTo((std::min)(rect.top, rect.bottom - client.Height()));
}

std::optional<CPoint> CanvasPane::ContentAt(CPoint screen) {
	CPoint at = screen;
	ScreenToClient(&at);
	CRect client;
	GetClientRect(client);
	if (!client.PtInRect(at)) return std::nullopt;
	at = ToContent(at);
	if (m_owner && m_owner->CanvasHidden(*this).PtInRect(at)) return std::nullopt;
	return at;
}

void CanvasPane::PlaceChild(HWND child, const CRect& rect, bool show) {
	CWindow window(child);
	// A child wholly in the part kept out of view (CanvasHidden) is hidden, as the pane's own drawing there is: otherwise
	// the name box of a row cut by the bottom edge would stand alone below the last whole row.
	if (show && m_owner) {
		CRect inHidden;
		if (inHidden.IntersectRect(rect, m_owner->CanvasHidden(*this)) && inHidden == rect) show = false;
	}
	if (!show) {
		if (ShownOnParent(window)) window.ShowWindow(SW_HIDE);
		return;
	}
	// SWP_NOCOPYBITS: the children move one after another, so a box moved over the next one leaves its own pixels there, and
	// that box would take them along when it moves.
	window.SetWindowPos(nullptr, rect.left, rect.top - m_scrollTop, rect.Width(), rect.Height(), SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOCOPYBITS);
}

void CanvasPane::OnPaint(CDCHandle) {
	CPaintDC paint(m_hWnd);
	Render(paint.m_hDC);
}

// A copy of the pane drawn into another DC, as PrintWindow and screenshots ask for it.
void CanvasPane::OnPrintClient(CDCHandle dc, UINT) {
	Render(dc);
}

void CanvasPane::Render(HDC target) {
	CRect client;
	GetClientRect(client);
	CMemoryDC dc(target, client);
	CRgn shape;
	const bool shaped = m_owner && m_owner->CanvasShape(*this, shape);
	if (shaped) DrawThemeParentBackground(m_hWnd, dc, client);
	const int unclipped = dc.SaveDC();
	if (shaped) dc.SelectClipRgn(shape);
	dc.FillSolidRect(client, m_owner ? m_owner->CanvasBackground(*this) : GetSysColor(COLOR_WINDOW));
	// SetViewportOrg returns whether it worked, not the old origin, which comes back through its last argument.
	CPoint oldOrigin;
	dc.SetViewportOrg(0, -m_scrollTop, &oldOrigin);
	const int saved = dc.SaveDC();
	if (m_owner) {
		// In content coordinates, as the origin is now.
		const CRect hidden = m_owner->CanvasHidden(*this);
		if (!hidden.IsRectEmpty()) dc.ExcludeClipRect(hidden);
	}
	m_scene.Paint(dc.m_hDC);
	dc.RestoreDC(saved);
	dc.SetViewportOrg(oldOrigin);
	if (m_owner) m_owner->CanvasOverlay(*this, dc.m_hDC);
	dc.RestoreDC(unclipped);
	const CRect thumb = ThumbRect();
	if (!thumb.IsRectEmpty()) {
		const COLORREF color = m_owner ? m_owner->CanvasThumbColor(*this) : RGB(0xa0, 0xa0, 0xa0);
		CBrush brush;
		brush.CreateSolidBrush(color);
		CPen pen;
		pen.CreatePen(PS_SOLID, 1, color);
		const HBRUSH oldBrush = dc.SelectBrush(brush);
		const HPEN oldPen = dc.SelectPen(pen);
		dc.RoundRect(thumb, CPoint(thumb.Width(), thumb.Width()));
		dc.SelectPen(oldPen);
		dc.SelectBrush(oldBrush);
	}
}

BOOL CanvasPane::OnMouseWheel(UINT, short delta, CPoint) {
	UINT lines = 3;
	SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
	const int pixels = m_wheel.Take(delta, wheel_steps::NotchPixels(lines, ClientHeight()));
	if (pixels != 0) ScrollTo(Snap(m_scrollTop - pixels, pixels < 0 ? 1 : -1));
	return TRUE;
}

const SceneHit* CanvasPane::HitAt(CPoint point) {
	if (m_owner && m_owner->CanvasHidden(*this).PtInRect(point)) return nullptr;
	return m_scene.HitAt(point);
}

void CanvasPane::SendMouse(Mouse event, CPoint client) {
	if (!m_owner) return;
	const CPoint point = ToContent(client);
	const SceneHit* hit = HitAt(point);
	if (hit && !hit->enabled) hit = nullptr;
	m_owner->CanvasMouse(*this, event, point, hit);
}

// A press on the thin bar drags it; a press beside its thumb pages there.
void CanvasPane::OnLButtonDown(UINT, CPoint point) {
	if (m_takesFocus) SetFocus();
	m_pressed = true;
	SetCapture();
	HideTip();
	if (PressBar(point)) return;
	PressAt(point);
	SendMouse(Mouse::Down, point);
}

void CanvasPane::PressAt(CPoint point) {
	m_press.Press(ButtonAt(point));
	if (m_press.Pressed()) Relayout();
}

std::optional<CanvasPane::HotHit> CanvasPane::ButtonAt(CPoint point) {
	const SceneHit* hit = HitAt(ToContent(point));
	if (!hit || !hit->enabled) return std::nullopt;
	return HotHit{ hit->action, hit->a, hit->b };
}

void CanvasPane::EndPressLook() {
	if (!m_press.Pressed()) return;
	m_press.End();
	Relayout();
}

bool CanvasPane::PressBar(CPoint point) {
	const CRect thumb = ThumbRect();
	if (thumb.IsRectEmpty()) return false;
	const CRect bar(thumb.left - 6, 0, thumb.right + 2, ClientHeight());
	if (!bar.PtInRect(point)) return false;
	if (!thumb.PtInRect(point)) {
		const int direction = point.y < thumb.top ? -1 : 1;
		ScrollTo(Snap(m_scrollTop + direction * ClientHeight() * 9 / 10, direction));
	}
	m_thumbDrag = true;
	m_thumbDragStartY = point.y;
	m_thumbDragStartTop = m_scrollTop;
	Invalidate();
	return true;
}

void CanvasPane::OnLButtonUp(UINT, CPoint point) {
	// Only the release of a press on the pane counts: the press that closed a list dropped down over it (which takes
	// that press) leaves its release here.
	if (GetCapture() != m_hWnd) return;
	m_pressed = false;
	ReleaseCapture();
	if (m_thumbDrag) {
		m_thumbDrag = false;
		ScrollTo(Snap(m_scrollTop, 0));
		Invalidate();
		return;
	}
	const bool looked = m_press.Pressed().has_value();
	m_click = m_press.Release(ButtonAt(point));
	if (looked) Relayout();
	SendMouse(Mouse::Up, point);
}

// On the thin bar the second press pages or drags as the first did; it never reaches what lies under the bar.
void CanvasPane::OnLButtonDblClk(UINT, CPoint point) {
	m_pressed = true;
	SetCapture();
	if (PressBar(point)) return;
	PressAt(point);
	SendMouse(Mouse::Double, point);
}

void CanvasPane::OnCaptureChanged(CWindow) {
	if (!m_pressed) return;
	m_pressed = false;
	EndPress();
}

void CanvasPane::EndPress() {
	HideTip();
	if (m_thumbDrag) {
		m_thumbDrag = false;
		ScrollTo(Snap(m_scrollTop, 0));
		Invalidate();
		return;
	}
	EndPressLook();
	if (m_owner) m_owner->CanvasMouse(*this, Mouse::Cancel, CPoint(), nullptr);
}

void CanvasPane::OnMouseMove(UINT, CPoint point) {
	if (!m_trackingLeave) {
		TRACKMOUSEEVENT track = { sizeof(track), TME_LEAVE, m_hWnd, 0 };
		m_trackingLeave = TrackMouseEvent(&track) != FALSE;
	}
	if (m_thumbDrag) {
		const CRect thumb = ThumbRect();
		const int travel = ClientHeight() - thumb.Height();
		if (travel > 0) ScrollTo(m_thumbDragStartTop + (point.y - m_thumbDragStartY) * (m_contentHeight - ClientHeight()) / travel);
		return;
	}
	{
		const CRect thumb = ThumbRect();
		const bool hot = !thumb.IsRectEmpty() && point.x >= thumb.left - 6;
		if (hot != m_thumbHot) {
			m_thumbHot = hot;
			Invalidate();
		}
	}
	const std::optional<HotHit> hot = ButtonAt(point);
	const bool changed = hot != m_hot;
	if (changed) {
		m_hot = hot;
		Relayout();
	}
	UpdateTip(TipCause::Mouse);
	SendMouse(Mouse::Move, point);
}

void CanvasPane::OnMouseLeave() {
	m_trackingLeave = false;
	HideTip();
	if (m_thumbHot) {
		m_thumbHot = false;
		Invalidate();
	}
	if (m_hot) {
		m_hot.reset();
		Relayout();
	}
	if (m_owner) m_owner->CanvasMouse(*this, Mouse::Leave, CPoint(), nullptr);
}

UINT CanvasPane::OnGetDlgCode(LPMSG message) {
	if (m_pressed && message && message->message == WM_KEYDOWN && message->wParam == VK_ESCAPE) return DLGC_WANTMESSAGE;
	SetMsgHandled(FALSE);
	return 0;
}

void CanvasPane::OnKeyDown(UINT key, UINT, UINT) {
	if (m_pressed && key == VK_ESCAPE) ReleaseCapture();
	else SetMsgHandled(FALSE);
}

BOOL CanvasPane::OnSetCursor(CWindow, UINT hitTest, UINT) {
	if (hitTest == HTCLIENT && m_hot) {
		SetCursor(LoadCursor(nullptr, IDC_HAND));
		return TRUE;
	}
	SetMsgHandled(FALSE);
	return FALSE;
}
