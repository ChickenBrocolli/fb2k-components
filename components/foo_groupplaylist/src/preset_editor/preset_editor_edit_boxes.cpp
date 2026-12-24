#include "stdafx.h"

#include "preset_editor/preset_editor_edit.h"
#include "preset_editor/preset_editor_edit_parts.h"
#include "language/ui_language.h"
#include "controls/ui_spacing.h"

// The open line's boxes in the Visual view of the edit pane: its chips or its pattern, its right end's, and the buttons
// beside them.

using namespace edit_parts;

// The line's box and, under it, its right end's. The one picked (state.line) takes the field buttons; a press on the other
// picks it. Beside the top box stand the line's buttons: splits or lists (a cover text line), Aa (a header line), and in
// the editor under "Sort order" the switch between chips and code, which shows the view a press goes to. The right end's
// tick stands under those buttons, or under beside when there are none.
int PresetEditPane::ComposeOpenLine(Scene& scene, CDCHandle dc, int left, int top, int right, size_t line, const CRect& beside) {
	EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	const PresetLine& open = state.lines[line];
	const bool inCode = line < state.code.size() && state.code[line];
	int boxRight = right;
	CRect nearest;
	// A button beside the top box, right to left; the last placed is the one nearest the boxes.
	const auto place = [&](int width) {
		const CRect button(boxRight - width, top + fonts.Px(6), boxRight, top + fonts.Px(34));
		boxRight = button.left - fonts.Px(6);
		nearest = button;
		return button;
	};
	if (m_popup) {
		const std::wstring icon = inCode ? VisualMark(fonts) : CodeMark(fonts);
		const std::wstring mark = icon.empty() ? TrW(inCode ? "Visual" : "Code") : icon;
		const HFONT markFont = icon.empty() ? fonts.normal.m_hFont : MarkFont(fonts);
		const CRect button = place(icon.empty() ? TextWidth(dc, markFont, mark) + fonts.Px(20) : fonts.Px(34));
		const bool hot = m_pane.IsHot(kLineMode);
		const bool pressed = m_pane.IsPressed(kLineMode);
		scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawUiButton(target, palette, fonts, button, mark, UiButtonLook::Normal, hot, true, markFont, pressed); });
		scene.Hit(button, kLineMode, 0, 0, true, TrW(inCode ? "Switch to visual builder" : "Switch to code"));
	}
	if (CanListLine(open)) {
		const CRect lists = place(fonts.Px(34));
		const bool listsHot = m_pane.IsHot(kLineLists);
		const bool listsPressed = m_pane.IsPressed(kLineLists);
		const bool on = open.lists;
		scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawListsButton(target, palette, fonts, lists, on, listsHot, listsPressed); });
		scene.Hit(lists, kLineLists, 0, 0, true, ListsTip(on));
	}
	if (open.kind == PresetLineKind::Header) {
		const CRect style = place(fonts.Px(34));
		const bool styleHot = m_pane.IsHot(kLineStyle);
		const bool stylePressed = m_pane.IsPressed(kLineStyle);
		const UiButtonLook look = open.style.IsPlain() ? UiButtonLook::Normal : UiButtonLook::On;
		scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawUiButton(target, palette, fonts, style, L"Aa", look, styleHot, true, nullptr, stylePressed); });
		// No tooltip while its popup is open: it would cover the size choices.
		scene.Hit(style, kLineStyle, 0, 0, true, StylePopupOpen() ? std::wstring() : TrW("Size and bold"));
		m_styleButtonPlace = style;
	}
	const size_t end = RightEndOf(state.lines, line);
	// With nothing beside the boxes and no row × to stand under, the tick takes a button's place.
	if (end != SIZE_MAX && nearest.IsRectEmpty() && beside.IsRectEmpty()) place(fonts.Px(34));
	const bool two = end != SIZE_MAX;
	int y = ComposeBox(scene, dc, left, top, boxRight, line, two);
	if (two) {
		const int endTop = y;
		y = ComposeBox(scene, dc, left, endTop, boxRight, end, true);
		const CRect column = nearest.IsRectEmpty() ? beside : nearest;
		const int size = fonts.Px(spacing::kTickSize);
		const int tickLeft = column.left + (column.Width() - size) / 2;
		const CRect square = TickSquare(fonts, tickLeft, CRect(tickLeft, endTop, tickLeft + size, endTop + OneRowBoxHeight()));
		const bool on = state.lines[end].shown;
		const bool hot = m_pane.IsHot(kRowShown, end);
		const bool noLine = RightEndHasNoLine(state.lines, end);
		scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawTick(target, palette, fonts, square, on, hot, noLine); });
		CRect target = square;
		target.InflateRect(fonts.Px(spacing::kTickHitMargin), fonts.Px(spacing::kTickHitMargin));
		scene.Hit(target, kRowShown, end, 0, true, RightEndTickTip(noLine));
	}
	return (std::max)(y, top + fonts.Px(34) + fonts.Px(8));
}

// The height of a box of chips with one row of them, which a box of code with one line of it keeps too.
int PresetEditPane::OneRowBoxHeight() const {
	const UiFonts& fonts = m_host->Fonts();
	return (std::max)(fonts.Px(40), UiChipHeight(fonts) + 2 * fonts.Px(spacing::kChipAreaPad));
}

// The line's chips (ComposeChips), or for a line edited as code its pattern, in an edit box when the line is picked.
// edged: the row has two boxes, and the picked one is edged in the part's colour.
int PresetEditPane::ComposeBox(Scene& scene, CDCHandle dc, int left, int top, int right, size_t line, bool edged) {
	EditorState& state = m_host->State();
	if (line >= state.code.size() || !state.code[line]) return ComposeChips(scene, dc, left, top, right, line, edged);
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	const bool picked = line == state.line;
	// As tall as the chip box for one line of code, so the line keeps its height when it switches; taller only as the
	// code wraps, up to six lines (the edit box scrolls past that).
	const int textWidth = right - left - fonts.Px(spacing::kEditTextLeft) - fonts.Px(spacing::kEditTextRight);
	const std::wstring code = Wide(state.lines[line].pattern);
	CRect measured(0, 0, (std::max)(textWidth, 1), 0);
	const HFONT codeFont = m_code.GetFont();
	const HFONT before = dc.SelectFont(codeFont);
	CRect oneLine(0, 0, 0, 0);
	dc.DrawText(L"Ag", 2, oneLine, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
	if (!code.empty()) dc.DrawText(code.c_str(), static_cast<int>(code.size()), measured, DT_CALCRECT | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
	dc.SelectFont(before);
	const int lineHeight = (std::max)(static_cast<int>(oneLine.Height()), 1);
	const int textHeight = (std::min)((std::max)(static_cast<int>(measured.Height()), lineHeight), 6 * lineHeight);
	const int oneRowBox = OneRowBoxHeight();
	const int pad = (std::max)((oneRowBox - lineHeight) / 2, fonts.Px(4));
	const CRect frame(left, top, right, top + (std::max)(textHeight + 2 * pad, oneRowBox));
	m_chips.AddTarget({ line, TakesBar(state.lines[line].kind), true, RectOf(frame), 0, {} });
	const std::wstring problem = ProblemText(ProblemOfPattern(state.lines[line].pattern));
	const COLORREF edge = !problem.empty() ? palette.danger : edged && picked ? PartColor(palette, PartOfKind(state.lines[line].kind)) : palette.border;
	const int edgeWidth = edged && picked ? fonts.Px(spacing::kFocusBorder) : 1;
	scene.Draw([=, &fonts, &palette](CDCHandle target) { FillRoundRect(target, frame, fonts.Px(spacing::kRadius), palette.box, edge, false, edgeWidth); });
	const CRect text(frame.left + fonts.Px(spacing::kEditTextLeft), frame.top + (frame.Height() - textHeight) / 2, frame.right - fonts.Px(spacing::kEditTextRight), frame.top + (frame.Height() - textHeight) / 2 + textHeight);
	if (picked) {
		m_codePlace = text;
	} else {
		scene.Draw([=, &palette](CDCHandle target) { DrawTextIn(target, codeFont, palette.text, code, text, DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX); });
		scene.Hit(frame, ChipEditor::kPickBox, line);
	}
	int y = frame.bottom + fonts.Px(spacing::kChipAreaPad);
	if (picked && !problem.empty() && !CaretIn(m_code.m_hWnd)) y = ComposeProblem(scene, dc, palette, fonts, problem, left, right, y) + fonts.Px(6);
	return y;
}

// A line's chips in a box; a right end's against the box's right edge, as the right end stands in the panel.
int PresetEditPane::ComposeChips(Scene& scene, CDCHandle dc, int left, int top, int right, size_t line, bool edged) {
	const EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	const PresetLineKind kind = state.lines[line].kind;
	const bool picked = line == state.line;
	ChipEditor::ChipBox box;
	box.line = line;
	box.left = left;
	box.top = top;
	box.right = right;
	box.minHeight = OneRowBoxHeight();
	box.use = picked ? ChipEditor::ChipBox::Use::Picked : ChipEditor::ChipBox::Use::Other;
	box.toEnd = IsRightEnd(kind);
	// A right end that does not show: switched off, or beside a line with nothing in it.
	box.off = box.toEnd && (!state.lines[line].shown || RightEndHasNoLine(state.lines, line));
	box.takesBar = TakesBar(kind);
	box.edge = edged && picked ? PartColor(palette, PartOfKind(kind)) : palette.border;
	box.edgeWidth = edged && picked ? fonts.Px(spacing::kFocusBorder) : 1;
	if (box.toEnd || picked) box.emptyHint = TrW(box.toEnd ? "Right end" : "Press a button below to put something in.");
	return m_chips.ComposeChips(scene, dc, box) + fonts.Px(spacing::kChipAreaPad);
}
