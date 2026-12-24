#pragma once

#include <optional>
#include <string>
#include <vector>

#include "controls/ui_kit.h"

// A list that drops down like a menu, drawn in the editor's colours: each row a name with a dimmed note beside it, under
// headings that cannot be chosen. It scrolls when long. A click or Enter chooses the row; Esc, a click outside it or the
// window losing focus closes it with nothing. The arrow keys, Page Up and Down, Home and End move the choice.
struct ListPopupRow {
	// A heading row when not empty; name and note are then unused.
	std::wstring heading;
	std::wstring name;
	std::wstring note;
};

// Opens under anchor (a rectangle on the screen, such as the button pressed), or above it where there is no room below,
// and waits until it closes. Gives back the index of the row chosen.
std::optional<size_t> RunListPopup(HWND owner, const CRect& anchor, const std::vector<ListPopupRow>& rows, const UiPalette& palette, const UiFonts& fonts);
