#pragma once

#include "controls/ui_kit.h"

// An edit box whose hint (EM_SETCUEBANNER) is drawn in the grey of a disabled button. Windows has one grey for hints,
// #575757, and a dark box hides it. An empty box without the cursor shows nothing but its hint, so its whole paint is
// made here; every other paint is the edit control's own.
class HintEdit : public CWindowImpl<HintEdit, CEdit> {
public:
	// Takes over an edit box. palette is the one the box's parent answers WM_CTLCOLOREDIT from.
	void Attach(HWND edit, const UiPalette& palette) {
		m_palette = &palette;
		SubclassWindow(edit);
	}

	BEGIN_MSG_MAP_EX(HintEdit)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
	END_MSG_MAP()

private:
	LRESULT OnPaint(UINT, WPARAM given, LPARAM, BOOL& handled) {
		wchar_t hint[64] = {};
		if (GetWindowTextLength() > 0 || ::GetFocus() == m_hWnd || !GetCueBannerText(hint, static_cast<int>(std::size(hint)))) {
			handled = FALSE;
			return 0;
		}
		if (given != 0) {
			DrawHint(reinterpret_cast<HDC>(given), hint);
		} else {
			CPaintDC paint(m_hWnd);
			DrawHint(paint.m_hDC, hint);
		}
		return 0;
	}

	void DrawHint(CDCHandle dc, const wchar_t* hint) {
		CRect client, text;
		GetClientRect(client);
		GetRect(text);
		const HBRUSH behind = reinterpret_cast<HBRUSH>(GetParent().SendMessage(WM_CTLCOLOREDIT, reinterpret_cast<WPARAM>(dc.m_hDC), reinterpret_cast<LPARAM>(m_hWnd)));
		dc.FillRect(client, behind);
		DrawTextIn(dc, GetFont(), m_palette->DisabledText(dc.GetBkColor()), hint, text, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
	}

	const UiPalette* m_palette = nullptr;
};
