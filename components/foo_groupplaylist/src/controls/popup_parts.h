#pragma once

#include <algorithm>

#include "controls/canvas_pane.h"
#include "controls/ui_kit.h"
#include "controls/ui_spacing.h"

// A CanvasPane that floats over the other panes of its parent, such as the popup under a chip.

// The popup's one-pixel edge around content width wide, down to bottom.
inline void DrawPopupEdge(Scene& scene, const UiPalette& palette, int width, int bottom) {
	scene.Draw([=, &palette](CDCHandle target) {
		const COLORREF edge = palette.buttonBorder;
		target.FillSolidRect(CRect(0, 0, width, 1), edge);
		target.FillSolidRect(CRect(0, bottom - 1, width, bottom), edge);
		target.FillSolidRect(CRect(0, 0, 1, bottom), edge);
		target.FillSolidRect(CRect(width - 1, 0, width, bottom), edge);
	});
}

// Under anchor (on the content of pane), the popup's left edge with the anchor's, within their parent; above it when it
// does not fit below.
inline void PlacePopup(CanvasPane& popup, const CanvasPane& pane, CRect anchor, int wantedWidth, const UiFonts& fonts) {
	const CWindow parent = popup.GetParent();
	CRect client;
	parent.GetClientRect(client);
	anchor.OffsetRect(0, -pane.ScrollTop());
	pane.MapWindowPoints(parent, anchor);
	const int margin = fonts.Px(spacing::kPopupMargin);
	const int width = (std::min)(wantedWidth, client.Width() - 2 * margin);
	CRect window;
	popup.GetWindowRect(window);
	const int height = window.Height() > 20 ? window.Height() : fonts.Px(spacing::kPopupStartHeight);
	const int left = (std::max)(static_cast<int>(client.left) + margin, (std::min)(static_cast<int>(anchor.left), static_cast<int>(client.right) - margin - width));
	int top = anchor.bottom + fonts.Px(spacing::kChipPopupOffset);
	if (top + height > client.bottom - margin) top = (std::max)(static_cast<int>(client.top) + margin, static_cast<int>(anchor.top) - fonts.Px(spacing::kChipPopupOffset) - height);
	popup.SetWindowPos(HWND_TOP, left, top, width, height, SWP_NOACTIVATE);
}

// As tall as what it holds, after a layout.
inline void FitPopup(CanvasPane& popup) {
	CRect window;
	popup.GetWindowRect(window);
	const int height = popup.ContentHeight();
	if (height > 0 && window.Height() != height) popup.SetWindowPos(nullptr, 0, 0, window.Width(), height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// Whether the focus went from the popup to another window of the same top window (Tab), which closes the popup as a press
// outside does. Another program taking the focus leaves it open.
inline bool FocusLeftPopup(const CanvasPane& popup) {
	const HWND focus = ::GetFocus();
	return focus && !popup.HasFocus() && ::GetAncestor(focus, GA_ROOT) == ::GetAncestor(popup.m_hWnd, GA_ROOT);
}
