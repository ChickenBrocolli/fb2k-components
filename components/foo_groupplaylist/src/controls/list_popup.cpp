#include "stdafx.h"

#include "controls/list_popup.h"
#include "controls/canvas_pane.h"
#include "controls/foreground_watch.h"
#include "controls/ui_spacing.h"

// The list runs its own message loop while it is open, as a menu does: the window under it keeps its focus and active
// look, keys go to the list, and a press elsewhere in the thread's windows closes it without reaching them.

namespace {

constexpr int kRowAction = 1;

class ListPopup : public CWindowImpl<ListPopup>, public CanvasPane::Owner {
public:
	DECLARE_WND_CLASS_EX(L"GroupPlaylistListPopup", CS_DROPSHADOW, -1)

	BEGIN_MSG_MAP_EX(ListPopup)
		MSG_WM_MOUSEACTIVATE(OnMouseActivate)
		MSG_WM_SIZE(OnSize)
	END_MSG_MAP()

	ListPopup(const std::vector<ListPopupRow>& rows, const UiPalette& palette, const UiFonts& fonts) : m_rows(rows), m_palette(palette), m_fonts(fonts) {}

	std::optional<size_t> Run(HWND owner, const CRect& anchor) {
		const HWND root = ::GetAncestor(owner, GA_ROOT);
		CRect place = Measure(anchor);
		Create(root, place, nullptr, WS_POPUP | WS_CLIPCHILDREN, WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE);
		if (!m_hWnd) return std::nullopt;
		m_canvas.SetTakesFocus(false);
		m_canvas.Create(m_hWnd, this);
		CRect client;
		GetClientRect(client);
		m_canvas.SetWindowPos(nullptr, client, SWP_NOZORDER | SWP_NOACTIVATE);
		ShowWindow(SW_SHOWNOACTIVATE);
		// Closed when the window it belongs to stops being the one in front, if it was in front when the list opened.
		// A change of the window in front comes inside GetMessage, which goes on waiting after it: a posted WM_NULL makes it
		// return so the loop looks, as EndDialog wakes a dialog's loop. The watch is in place before the loop first looks.
		const bool rootWasForeground = ::GetForegroundWindow() == root;
		const ForegroundWatch watch([this] { PostMessage(WM_NULL); });

		MSG msg;
		while (!m_done) {
			if (!::IsWindow(root) || !::IsWindowVisible(root) || (rootWasForeground && ::GetForegroundWindow() != root)) break;
			const BOOL got = ::GetMessage(&msg, nullptr, 0, 0);
			if (got == 0) {
				::PostQuitMessage(static_cast<int>(msg.wParam));
				break;
			}
			if (got < 0) break;
			if (Intercept(msg)) continue;
			::TranslateMessage(&msg);
			::DispatchMessage(&msg);
		}
		// Windows destroys the list with the window it belongs to, which may have ended the loop.
		if (IsWindow()) DestroyWindow();
		return m_chosen;
	}

private:
	bool Inside(HWND window) const { return window == m_hWnd || ::IsChild(m_hWnd, window); }

	// What the list takes from the thread's messages before they reach their windows.
	bool Intercept(const MSG& msg) {
		switch (msg.message) {
		case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN:
		case WM_LBUTTONDBLCLK: case WM_RBUTTONDBLCLK: case WM_MBUTTONDBLCLK:
		case WM_NCLBUTTONDOWN: case WM_NCRBUTTONDOWN: case WM_NCMBUTTONDOWN: case WM_NCXBUTTONDOWN:
			if (Inside(msg.hwnd)) return false;
			m_done = true;
			return true;
		case WM_MOUSEWHEEL: {
			CRect window;
			GetWindowRect(window);
			if (window.PtInRect(CPoint(GET_X_LPARAM(msg.lParam), GET_Y_LPARAM(msg.lParam)))) m_canvas.SendMessage(msg.message, msg.wParam, msg.lParam);
			return true;
		}
		case WM_KEYDOWN:
			Key(static_cast<UINT>(msg.wParam));
			return true;
		case WM_SYSKEYDOWN:
			m_done = true;
			return true;
		case WM_KEYUP: case WM_CHAR: case WM_DEADCHAR: case WM_SYSKEYUP: case WM_SYSCHAR:
			return true;
		default:
			return false;
		}
	}

	void Key(UINT key) {
		const int page = (std::max)(1, m_canvas.ClientHeight() / (std::max)(1, m_fonts.Px(26)) - 1);
		switch (key) {
		case VK_ESCAPE: m_done = true; return;
		case VK_RETURN:
			if (m_selected) Choose(*m_selected);
			return;
		case VK_DOWN: Step(1, 1); return;
		case VK_UP: Step(-1, 1); return;
		case VK_NEXT: Step(1, page); return;
		case VK_PRIOR: Step(-1, page); return;
		case VK_HOME: m_selected.reset(); Step(1, 1); return;
		case VK_END: m_selected = m_rows.size(); Step(-1, 1); return;
		default: return;
		}
	}

	// Moves the choice count rows in direction, over headings, stopping at either end; the first row when there is none.
	void Step(int direction, int count) {
		std::optional<size_t> at = m_selected;
		if (!at) {
			at = direction > 0 ? SIZE_MAX : m_rows.size();
			count = 1;
		}
		size_t walk = *at;
		std::optional<size_t> found;
		for (;;) {
			walk += direction;
			if (walk >= m_rows.size()) break;
			if (!m_rows[walk].heading.empty()) continue;
			found = walk;
			if (--count == 0) break;
		}
		if (!found) return;
		Select(*found);
	}

	void Select(size_t row) {
		if (m_selected == row) return;
		m_selected = row;
		m_canvas.Relayout();
		if (row < m_places.size()) m_canvas.ScrollToShow(m_places[row]);
	}

	void Choose(size_t row) {
		if (row >= m_rows.size() || !m_rows[row].heading.empty()) return;
		m_chosen = row;
		m_done = true;
	}

	int Pad() const { return m_fonts.Px(10); }
	int RowHeight(const ListPopupRow& row) const { return row.heading.empty() ? m_fonts.Px(26) : m_fonts.Px(24); }

	// The window's place on the screen: as wide as the names and notes need within limits, as tall as the rows within the
	// room under (or over) anchor.
	CRect Measure(const CRect& anchor) {
		CClientDC screen(nullptr);
		int names = 0;
		int notes = 0;
		int height = 2 * m_fonts.Px(4);
		for (const ListPopupRow& row : m_rows) {
			height += RowHeight(row);
			if (!row.heading.empty()) {
				names = (std::max)(names, TextWidth(screen.m_hDC, m_fonts.caption, row.heading));
				continue;
			}
			names = (std::max)(names, TextWidth(screen.m_hDC, m_fonts.normal, row.name));
			notes = (std::max)(notes, TextWidth(screen.m_hDC, m_fonts.normal, row.note));
		}
		m_nameWidth = names + m_fonts.Px(20);
		MONITORINFO monitor = { sizeof(monitor) };
		GetMonitorInfo(MonitorFromRect(anchor, MONITOR_DEFAULTTONEAREST), &monitor);
		const CRect work(monitor.rcWork);
		const int width = (std::min)((std::min)(2 * Pad() + m_nameWidth + notes + m_fonts.Px(8), m_fonts.Px(720)), work.Width());
		const int below = work.bottom - anchor.bottom;
		const int above = anchor.top - work.top;
		const int tallest = m_fonts.Px(460);
		const bool down = below >= (std::min)(height, tallest) || below >= above;
		const int room = (std::min)(tallest, down ? below : above);
		height = (std::min)(height, room);
		const int left = (std::max)(static_cast<int>(work.left), (std::min)(static_cast<int>(anchor.left), static_cast<int>(work.right) - width));
		const int top = down ? anchor.bottom : anchor.top - height;
		return CRect(left, top, left + width, top + height);
	}

	int ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle, int width) override {
		const UiPalette& palette = m_palette;
		const UiFonts& fonts = m_fonts;
		m_places.assign(m_rows.size(), CRect());
		const int pad = Pad();
		const int right = width - fonts.Px(4);
		int y = fonts.Px(4);
		for (size_t index = 0; index < m_rows.size(); ++index) {
			const ListPopupRow& row = m_rows[index];
			const CRect place(fonts.Px(4), y, right, y + RowHeight(row));
			m_places[index] = place;
			y = place.bottom;
			if (!row.heading.empty()) {
				const std::wstring heading = row.heading;
				scene.Draw([=, &fonts, &palette](CDCHandle target) {
					DrawTextIn(target, fonts.caption, palette.muted, heading, CRect(place.left + pad - fonts.Px(4), place.top + fonts.Px(4), place.right, place.bottom), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
				});
				continue;
			}
			const bool selected = m_selected == index;
			const std::wstring name = row.name;
			const std::wstring note = row.note;
			const int nameRight = place.left + pad - fonts.Px(4) + m_nameWidth;
			scene.Draw([=, &fonts, &palette](CDCHandle target) {
				if (selected) FillRoundRect(target, place, fonts.Px(spacing::kSmallRadius), palette.buttonOn, palette.buttonOn);
				DrawTextIn(target, fonts.normal, palette.text, name, CRect(place.left + pad - fonts.Px(4), place.top, nameRight, place.bottom), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
				DrawTextIn(target, fonts.normal, palette.muted, note, CRect(nameRight, place.top, place.right - fonts.Px(6), place.bottom), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
			});
			scene.Hit(place, kRowAction, index);
		}
		(void)pane;
		return y + fonts.Px(4);
	}

	void CanvasMouse(CanvasPane&, CanvasPane::Mouse event, CPoint, const SceneHit* hit) override {
		if (!hit || hit->action != kRowAction) return;
		if (event == CanvasPane::Mouse::Move) Select(hit->a);
		else if (event == CanvasPane::Mouse::Up) Choose(hit->a);
	}

	COLORREF CanvasBackground(CanvasPane&) override { return m_palette.box; }
	COLORREF CanvasThumbColor(CanvasPane&) override { return m_palette.faint; }

	void CanvasOverlay(CanvasPane& pane, CDCHandle dc) override {
		CRect client;
		pane.GetClientRect(client);
		const COLORREF edge = m_palette.buttonBorder;
		dc.FillSolidRect(CRect(0, 0, client.right, 1), edge);
		dc.FillSolidRect(CRect(0, client.bottom - 1, client.right, client.bottom), edge);
		dc.FillSolidRect(CRect(0, 0, 1, client.bottom), edge);
		dc.FillSolidRect(CRect(client.right - 1, 0, client.right, client.bottom), edge);
	}

	int OnMouseActivate(CWindow, UINT, UINT) { return MA_NOACTIVATE; }
	void OnSize(UINT, CSize size) {
		if (m_canvas.m_hWnd) m_canvas.SetWindowPos(nullptr, 0, 0, size.cx, size.cy, SWP_NOZORDER | SWP_NOACTIVATE);
	}

	const std::vector<ListPopupRow>& m_rows;
	const UiPalette& m_palette;
	const UiFonts& m_fonts;
	CanvasPane m_canvas;
	std::vector<CRect> m_places;
	std::optional<size_t> m_selected;
	std::optional<size_t> m_chosen;
	int m_nameWidth = 0;
	bool m_done = false;
};

} // namespace

std::optional<size_t> RunListPopup(HWND owner, const CRect& anchor, const std::vector<ListPopupRow>& rows, const UiPalette& palette, const UiFonts& fonts) {
	if (rows.empty()) return std::nullopt;
	ListPopup popup(rows, palette, fonts);
	return popup.Run(owner, anchor);
}
