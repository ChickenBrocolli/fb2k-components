#pragma once

#include <optional>
#include <string>

#include "controls/press_state.h"
#include "controls/tip_wait.h"
#include "controls/ui_kit.h"
#include "controls/wheel_steps.h"

// The child's own WS_VISIBLE. IsWindowVisible asks every parent as well, so it is false for all the children of a dialog
// that lays itself out before it first appears.
inline bool ShownOnParent(HWND child) { return child && (::GetWindowLongPtr(child, GWL_STYLE) & WS_VISIBLE) != 0; }

// A window its owner paints through a Scene, scrolled up and down. The owner lays out the content for the window's
// width (Compose) and hears of the mouse on it. Points given to the owner are in content coordinates, which move with
// the scroll; child windows the owner places on the content are moved with it (PlaceChild).
class CanvasPane : public CWindowImpl<CanvasPane> {
public:
	DECLARE_WND_CLASS_EX(L"GroupPlaylistCanvas", CS_DBLCLKS, -1)

	// Cancel: a press ends without its release, as when another window takes the mouse (Alt+Tab) or the mouse is let go
	// (ReleaseCapture, as Esc does); what the press started is dropped.
	enum class Mouse { Down, Up, Move, Double, Leave, Cancel };

	class Owner {
	public:
		// Lays the content out for width, into scene, and gives back its height.
		virtual int ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) = 0;
		virtual void CanvasMouse(CanvasPane& pane, Mouse event, CPoint point, const SceneHit* hit) = 0;
		virtual COLORREF CanvasBackground(CanvasPane& pane) = 0;
		// After a scroll or a new layout, for child windows that sit on the content.
		virtual void CanvasPlaced(CanvasPane&) {}
		// WM_COMMAND from a child window, such as EN_CHANGE of an edit box on the content.
		virtual void CanvasCommand(CanvasPane&, UINT, int, HWND) {}
		// The keyboard focus came to the pane or an edit box on it, or left one (HasFocus).
		virtual void CanvasFocusMoved(CanvasPane&) {}
		// The colours of an edit box or a static control (a link) on the content, or null for the default.
		virtual HBRUSH CanvasChildColors(CanvasPane&, HDC, HWND) { return nullptr; }
		virtual COLORREF CanvasThumbColor(CanvasPane&) { return RGB(0xa0, 0xa0, 0xa0); }
		// Drawn over the content in client coordinates, not scrolled, such as the shadow of a window lying on the pane.
		virtual void CanvasOverlay(CanvasPane&, CDCHandle) {}
		// A part of the content kept out of view, in content coordinates, such as a row cut by the bottom edge: the
		// content is not drawn there, the background shows, and the mouse and the tooltips find nothing there. Empty
		// when all of it shows.
		virtual CRect CanvasHidden(CanvasPane&) { return CRect(); }
		// Where the pane shows, in client coordinates, when it lies on a shape its parent draws, such as a card: there it
		// fills its background and draws its content and the overlay; elsewhere the parent's own painting shows through
		// (WM_PRINTCLIENT to the parent). False: all of the client is the pane's.
		virtual bool CanvasShape(CanvasPane&, CRgn& /*shape*/) { return false; }
		// Where a scroll by the wheel, a page or the thumb comes to rest, near top: direction 1 scrolls down, -1 up, 0 the
		// end of a thumb drag.
		virtual int CanvasSnap(CanvasPane&, int top, int /*direction*/) { return top; }
		// A timer the owner set on the pane (SetTimer on its window) went off.
		virtual void CanvasTimer(CanvasPane&, UINT_PTR) {}

	protected:
		~Owner() = default;
	};

	// How the tooltips of hits with a tip look: Windows' tooltip in dark mode or not, gap pixels under what the mouse is
	// on. No tooltips until it is set.
	struct TipLook {
		bool dark = false;
		int gap = 6;
	};

	void Create(HWND parent, Owner* owner, bool visible = true);
	// Call after Create: the tooltip needs the pane's window.
	void SetTipLook(const TipLook& look);
	// A press gives the pane the keyboard focus unless set false, as in a list that drops down and leaves the focus where
	// it was.
	void SetTakesFocus(bool takes) { m_takesFocus = takes; }
	bool HasFocus() const {
		const HWND focus = ::GetFocus();
		return focus && (focus == m_hWnd || IsChild(focus));
	}
	// Lays the content out again and repaints.
	void Relayout();
	int ScrollTop() const { return m_scrollTop; }
	int ContentHeight() const { return m_contentHeight; }
	void ScrollTo(int top);
	// Scrolls the least that shows rect, given in content coordinates.
	void ScrollToShow(const CRect& rect);
	// The place on the content under a point of the screen; nothing off the pane, nor where the content is kept out of view
	// (CanvasHidden).
	std::optional<CPoint> ContentAt(CPoint screen);
	// A child window of the pane at rect in content coordinates, hidden when show is false.
	void PlaceChild(HWND child, const CRect& rect, bool show);
	bool IsHot(int action, size_t a = 0, size_t b = 0) const {
		return m_hot && m_hot->action == action && m_hot->a == a && m_hot->b == b;
	}
	// Held down with the pointer on it: a button draws its pressed look (PressState).
	bool IsPressed(int action, size_t a = 0, size_t b = 0) const { return m_press.LooksPressed({ action, a, b }, m_hot); }
	// While the owner hears of a release (Mouse::Up): whether it is over what the press began on, as a button asks to act.
	bool IsClick() const { return m_click; }
	const Scene& CurrentScene() const { return m_scene; }
	int ClientHeight() const {
		CRect client;
		GetClientRect(client);
		return client.Height();
	}
	// The thin scroll bar at the right edge: kBarInset from the edge, BarSpace() with the bar at rest.
	static constexpr int kBarInset = 2;
	static int BarSpace();

	BEGIN_MSG_MAP_EX(CanvasPane)
		MSG_WM_PAINT(OnPaint)
		MSG_WM_PRINTCLIENT(OnPrintClient)
		MSG_WM_ERASEBKGND(OnEraseBackground)
		MSG_WM_SIZE(OnSize)
		MSG_WM_MOUSEWHEEL(OnMouseWheel)
		MSG_WM_LBUTTONDOWN(OnLButtonDown)
		MSG_WM_LBUTTONDBLCLK(OnLButtonDblClk)
		MSG_WM_LBUTTONUP(OnLButtonUp)
		MSG_WM_MOUSEMOVE(OnMouseMove)
		MSG_WM_MOUSELEAVE(OnMouseLeave)
		MSG_WM_CAPTURECHANGED(OnCaptureChanged)
		MSG_WM_GETDLGCODE(OnGetDlgCode)
		MSG_WM_KEYDOWN(OnKeyDown)
		MSG_WM_SETCURSOR(OnSetCursor)
		MSG_WM_COMMAND(OnCommand)
		MSG_WM_CTLCOLOREDIT(OnCtlColorChild)
		MSG_WM_CTLCOLORSTATIC(OnCtlColorChild)
		MSG_WM_CLOSE(OnClose)
		MSG_WM_SETFOCUS(OnFocusMoved)
		MSG_WM_KILLFOCUS(OnFocusMoved)
		MSG_WM_TIMER(OnTimer)
		MSG_WM_DESTROY(OnDestroy)
	END_MSG_MAP()

private:
	struct HotHit {
		int action;
		size_t a;
		size_t b;
		bool operator==(const HotHit&) const = default;
	};

	void Compose();
	void ClampScroll();
	int Snap(int top, int direction) { return m_owner ? m_owner->CanvasSnap(*this, top, direction) : top; }
	// The thin bar's thumb, in client coordinates; empty when the content fits.
	CRect ThumbRect() const;
	int ThumbWidth() const;
	CPoint ToContent(CPoint client) const { return CPoint(client.x, client.y + m_scrollTop); }
	// What the mouse finds at point, on the content: nothing where the owner keeps the content out of view.
	const SceneHit* HitAt(CPoint point);
	void SendMouse(Mouse event, CPoint client);
	// The tooltip follows the hit under the mouse that has a tip; none where it has none, nor while a button is held down.
	// Only the mouse brings one up. A new layout under a resting mouse takes away what no longer fits there: what was just
	// dropped does not show its tip until the mouse moves.
	enum class TipCause { Mouse, Layout };
	void UpdateTip(TipCause cause);
	void HideTip();
	void ShowTip(const std::wstring& text, const CRect& anchor);
	// The pane's one tool in its tooltip control.
	TOOLINFO TipTool() const;
	static constexpr UINT_PTR kTipTool = 1;
	// How long Windows' tooltip waits before it first shows.
	int TipWaitMs() const;
	void OnDestroy();

	void OnPaint(CDCHandle);
	void OnPrintClient(CDCHandle dc, UINT options);
	void Render(HDC target);
	BOOL OnEraseBackground(CDCHandle) { return TRUE; }
	void OnSize(UINT, CSize) { Relayout(); }
	BOOL OnMouseWheel(UINT, short delta, CPoint);
	void OnLButtonDown(UINT, CPoint point);
	// The second press of a double click, released as the first.
	void OnLButtonDblClk(UINT, CPoint point);
	// A press at point (client coordinates) on the thin bar: pages beside the thumb and starts dragging it. False off
	// the bar.
	bool PressBar(CPoint point);
	void OnLButtonUp(UINT, CPoint point);
	void OnMouseMove(UINT, CPoint point);
	void OnMouseLeave();
	// A held press ends here without its release: another window took the mouse (Alt+Tab), or the pane let it go (Esc).
	void OnCaptureChanged(CWindow);
	void EndPress();
	void PressAt(CPoint point);
	// What acts at point (client coordinates), if anything.
	std::optional<HotHit> ButtonAt(CPoint point);
	void EndPressLook();
	// While a press is held, Esc ends it rather than closing the dialog the pane is in.
	UINT OnGetDlgCode(LPMSG message);
	void OnKeyDown(UINT key, UINT, UINT);
	BOOL OnSetCursor(CWindow, UINT hitTest, UINT);
	void OnCommand(UINT code, int id, CWindow control) {
		if (!m_owner) return;
		m_owner->CanvasCommand(*this, code, id, control);
		if (code == EN_SETFOCUS || code == EN_KILLFOCUS) m_owner->CanvasFocusMoved(*this);
	}
	void OnFocusMoved(CWindow) {
		if (m_owner) m_owner->CanvasFocusMoved(*this);
		SetMsgHandled(FALSE);
	}
	// A multi-line edit box closes its parent on Esc, taking the pane for the dialog. The window hears Esc instead.
	void OnClose() { ::PostMessage(GetAncestor(m_hWnd, GA_ROOT), WM_COMMAND, IDCANCEL, 0); }
	// The pane's own timer for a delayed tooltip; the others are the owner's.
	void OnTimer(UINT_PTR timer);
	static constexpr UINT_PTR kTipTimer = 0x7469;
	HBRUSH OnCtlColorChild(CDCHandle dc, CWindow child) {
		const HBRUSH brush = m_owner ? m_owner->CanvasChildColors(*this, dc, child) : nullptr;
		if (!brush) SetMsgHandled(FALSE);
		return brush;
	}

	Owner* m_owner = nullptr;
	Scene m_scene;
	int m_contentHeight = 0;
	int m_scrollTop = 0;
	std::optional<HotHit> m_hot;
	PressState<HotHit> m_press;
	bool m_click = false;
	bool m_trackingLeave = false;
	bool m_composing = false;
	bool m_takesFocus = true;
	// A press on the pane holds the mouse until its release; false once the release or a loss of the mouse ended it.
	bool m_pressed = false;
	// Dragging the thumb: where the drag started and the scroll then.
	bool m_thumbDrag = false;
	int m_thumbDragStartY = 0;
	int m_thumbDragStartTop = 0;
	bool m_thumbHot = false;
	wheel_steps::WheelSteps m_wheel;
	CToolTipCtrl m_tip;
	std::optional<TipLook> m_tipLook;
	// The tip on screen and what it is under; empty when none shows.
	std::wstring m_tipText;
	CRect m_tipAnchor;
	// A delayed tooltip waiting for its timer, and where it will show.
	std::wstring m_waitingTip;
	CRect m_waitingAnchor;
	TipWait m_tipWait;
};
