#pragma once

#include <functional>

#include <libPPUI/win32_op.h>

// The picture that follows the pointer while something is dragged: a small layered window that Windows blends at a fixed
// transparency over whatever is under it, which the mouse passes through and which never takes the focus.
class DragGhost : public CWindowImpl<DragGhost> {
public:
	DECLARE_WND_CLASS_EX(L"GroupPlaylistDragGhost", 0, -1)

	BEGIN_MSG_MAP_EX(DragGhost)
		MSG_WM_NCHITTEST(OnNcHitTest)
	END_MSG_MAP()

	~DragGhost() {
		if (m_hWnd) DestroyWindow();
	}

	// Shows the picture draw makes, size big, with its top-left corner at at on the screen. The picture is given before the
	// window shows, not in WM_PAINT: Windows keeps a layered window's old picture while it is hidden, and would show that
	// first.
	void Show(HWND owner, CSize size, CPoint at, const std::function<void(CDCHandle, const CRect&)>& draw) {
		if (!m_hWnd) {
			CRect none(0, 0, 1, 1);
			Create(owner, none, nullptr, WS_POPUP, WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST);
		}
		CClientDC screen(nullptr);
		CDC dc;
		dc.CreateCompatibleDC(screen);
		CBitmap picture;
		picture.CreateCompatibleBitmap(screen, size.cx, size.cy);
		const HBITMAP old = dc.SelectBitmap(picture);
		draw(dc.m_hDC, CRect(CPoint(0, 0), size));
		CPoint origin(0, 0);
		BLENDFUNCTION blend = { AC_SRC_OVER, 0, 170, 0 };
		WIN32_OP_D(::UpdateLayeredWindow(m_hWnd, screen, &at, &size, dc, &origin, 0, &blend, ULW_ALPHA));
		dc.SelectBitmap(old);
		SetWindowPos(HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
	}

	void MoveTo(CPoint at) {
		if (m_hWnd && IsWindowVisible()) SetWindowPos(nullptr, at.x, at.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
	}

	void Hide() {
		if (m_hWnd && IsWindowVisible()) ShowWindow(SW_HIDE);
	}

	bool Shown() const { return m_hWnd && IsWindowVisible(); }

private:
	UINT OnNcHitTest(CPoint) { return static_cast<UINT>(HTTRANSPARENT); }
};
