#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "controls/canvas_pane.h"
#include "controls/ui_kit.h"
#include "language/field_names.h"
#include "language/ui_language.h"
#include "preset_editor/chip_drop.h"
#include "text/pattern_chips.h"

inline std::wstring Wide(const std::string& text) {
	return std::wstring(pfc::stringcvt::string_os_from_utf8(text.c_str()));
}

// How a chip looks, and what its label and tooltip say: for the chip editor (chip_editor.h) and the windows that show one.
namespace chip_parts {

// A place of the last layout as the drop rules take it (chip_drop.h).
inline ChipRect RectOf(const CRect& rect) {
	return { rect.left, rect.top, rect.right, rect.bottom };
}

// Text in quotes, so its spaces show: " - ".
inline std::wstring QuotedText(const std::string& text) {
	return L"\"" + Wide(text) + L"\"";
}

// differs: a field that splits at every track there.
inline UiChipLook LookOf(const PatternChip& chip, bool differs) {
	switch (chip.kind) {
	case PatternChip::Kind::Field: return differs ? UiChipLook::PerTrack : UiChipLook::Field;
	case PatternChip::Kind::Text: return UiChipLook::Text;
	default: return UiChipLook::Code;
	}
}

// The width of a slot for this text: the text and a little room, never less than two letters.
inline int SlotWidth(CDCHandle dc, HFONT font, const UiFonts& fonts, const std::string& text) {
	return (std::max)(TextWidth(dc, font, Wide(text)) + fonts.Px(10), fonts.Px(24));
}

// A chip's label. A field has the text before and after it, muted ("Disc " + Disc number). A text chip is in quotes; the
// selected one has a slot between them for its edit box.
inline std::vector<UiChipPart> ChipParts(const PatternChip& chip, bool selected, CDCHandle dc, const UiFonts& fonts) {
	switch (chip.kind) {
	case PatternChip::Kind::Field: {
		std::vector<UiChipPart> parts;
		if (!chip.before.empty()) parts.push_back({ Wide(chip.before), true });
		parts.push_back({ Wide(ShortFieldName(chip.text)), false });
		if (!chip.after.empty()) parts.push_back({ Wide(chip.after), true });
		return parts;
	}
	case PatternChip::Kind::Text:
		if (selected) return { { L"\"", false }, { L"", false, SlotWidth(dc, fonts.code, fonts, chip.text) }, { L"\"", false } };
		return { { QuotedText(chip.text), false } };
	default: return { { Wide(chip.text), false } };
	}
}

// The tooltip of a field chip, a line each: its code ("%album artist%"), what the field gives (none for a field the menu
// does not list), and note (FieldNote).
inline std::wstring FieldTip(const std::string& field, const std::wstring& note = {}) {
	const std::wstring code = L"%" + Wide(field) + L"%";
	const std::string description = FieldDescription(field);
	std::wstring tip = description.empty() ? code : code + L"\n" + Wide(description);
	if (!note.empty()) tip += L"\n" + note;
	return tip;
}

// Why a field's chip is orange: it splits at every track here.
inline std::wstring FieldNote(bool perTrack) {
	return perTrack ? TrW("Differs per track") : std::wstring();
}

// The editor's tooltips: Windows' own, in the editor's theme, a little under what the mouse is on.
inline CanvasPane::TipLook EditorTipLook(const UiFonts& fonts, const UiPalette& palette) {
	CanvasPane::TipLook tip;
	tip.dark = palette.dark;
	tip.gap = fonts.Px(6);
	return tip;
}

inline std::string WindowText(HWND window) {
	pfc::string8 text;
	uGetWindowText(window, text);
	return OneLine(text.c_str());
}

// The pattern in a code box, which holds a whole pattern and takes more than one line.
inline std::string CodeBoxPattern(HWND box) {
	pfc::string8 text;
	uGetWindowText(box, text);
	return OneLinePattern(text.c_str());
}

// The marks of the two views, from Windows' icon font: Code (E943) and blocks (ECA5) for Visual. Where the font cannot
// draw both (Wine has no icon font), neither has a mark and the views go by their names alone; nothing stands in.
inline std::wstring CodeMark(const UiFonts& fonts) { return fonts.viewIcons ? UiFonts::kCodeIcon : L""; }
inline std::wstring VisualMark(const UiFonts& fonts) { return fonts.viewIcons ? UiFonts::kBlocksIcon : L""; }
inline HFONT MarkFont(const UiFonts& fonts) { return fonts.icons.m_hFont; }

} // namespace chip_parts
