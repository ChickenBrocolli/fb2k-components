#include "stdafx.h"

#include "preset_editor/preset_editor_edit.h"
#include "preset_editor/preset_editor_edit_parts.h"
#include "groups/group_keys.h"
#include "language/ui_language.h"
#include "controls/popup_parts.h"
#include "controls/ui_spacing.h"

// Two parts of the edit pane beside the open line's chips:
// - the field buttons, which put fields and separators in the open line (ChipEditor). In the Visual view they are docked
//   under the lines; in the editor under "Sort order" they come under the chips, without what a sort order cannot use: the
//   fields of the whole group and the separators.
// - the popup with a header line's size and bold.

using namespace edit_parts;

int PresetEditPane::ComposePalette(Scene& scene, CDCHandle dc, int left, int top, int right) {
	const EditorState& state = m_host->State();
	const UiFonts& fonts = m_host->Fonts();
	const bool lineOpen = state.line < state.lines.size();
	// The docked buttons are greyed while the sort line is open: the editor under "Sort order" has its own. With no line
	// open a field or separator can still be dragged to a row; only the buttons that need an open line are greyed.
	const bool sortOpen = !m_popup && lineOpen && state.lines[state.line].kind == PresetLineKind::Sort;
	const bool open = lineOpen && !sortOpen;
	const bool inCode = open && state.InCode();

	ChipEditor::ItemLayout layout;
	layout.left = left;
	layout.top = top;
	layout.right = right;
	layout.labelWidth = TextWidth(dc, fonts.normal, TrW("Separators"));
	for (const FieldGroup& fields : FieldGroups()) layout.labelWidth = (std::max)(layout.labelWidth, TextWidth(dc, fonts.normal, TrW(fields.name)));
	layout.labelWidth += fonts.Px(12);
	layout.rowHeight = fonts.Px(26);
	layout.gap = fonts.Px(spacing::kFieldButtonGap);
	layout.ground = CanvasBackground(m_popup ? m_pane : m_palette);

	using Kind = ChipEditor::Item::Kind;
	std::vector<ChipEditor::ItemRow> rows;
	for (const FieldGroup& fields : FieldGroups()) {
		if (m_popup && !fields.inSortOrder) continue;
		ChipEditor::ItemRow row{ TrW(fields.name), {} };
		for (const char* field : fields.fields) row.items.push_back({ Kind::Field, field, !sortOpen, open && SplitsPerTrack(field, state.lines[state.line]) });
		rows.push_back(std::move(row));
	}
	// The sort order starts as the file path: a chip of its own, so a removed path can come back.
	if (m_popup) rows.push_back({ TrW("File"), { { Kind::Field, kFilePathField, open } } });
	rows.push_back({ std::wstring(), { { Kind::MoreFields, {}, open } } });
	if (!m_popup) {
		ChipEditor::ItemRow row{ TrW("Separators"), {} };
		for (const char* separator : kSeparators) {
			row.items.push_back({ Kind::Text, separator, !sortOpen && (!open || TakesChip(TakesBar(state.lines[state.line].kind), TextChip(separator))) });
		}
		row.items.push_back({ Kind::TypeText, {}, open && !inCode });
		rows.push_back(std::move(row));
	}
	return m_chips.ComposeItems(scene, dc, m_popup ? m_pane : m_palette, layout, rows);
}

// The field buttons docked at the bottom of the card, on its tinted ground under a thin line (CanvasOverlay).
int PresetEditPane::ComposeDock(Scene& scene, CDCHandle dc, int width) {
	const UiFonts& fonts = m_host->Fonts();
	const int left = ColumnLeft();
	const int right = ColumnRight(width);
	return ComposePalette(scene, dc, left + fonts.Px(spacing::kPanelInset), 1 + fonts.Px(spacing::kPanelTopInset), right - fonts.Px(spacing::kPanelInset)) + fonts.Px(6);
}

void PresetEditPane::PlaceDock() {
	if (m_popup || !m_palette.m_hWnd || m_place.IsRectEmpty()) return;
	const UINT flags = SWP_NOZORDER | SWP_NOACTIVATE;
	if (m_codeView) {
		for (CanvasPane* pane : { &m_parts, &m_palette }) {
			if (ShownOnParent(*pane)) pane->ShowWindow(SW_HIDE);
		}
		m_pane.SetWindowPos(nullptr, m_place, flags);
		return;
	}
	const int partsHeight = (std::min)(PartsHeight(), m_place.Height() / 3);
	m_parts.SetWindowPos(nullptr, m_place.left, m_place.top, m_place.Width(), partsHeight, flags | SWP_SHOWWINDOW);
	// As tall as its buttons at this width, which a first layout measures.
	m_palette.SetWindowPos(nullptr, m_place.left, m_place.bottom - 1, m_place.Width(), 1, flags);
	m_palette.Relayout();
	const int height = (std::min)(m_palette.ContentHeight(), (m_place.Height() - partsHeight) * 2 / 3);
	m_palette.SetWindowPos(nullptr, m_place.left, m_place.bottom - height, m_place.Width(), height, flags | SWP_SHOWWINDOW);
	m_pane.SetWindowPos(nullptr, m_place.left, m_place.top + partsHeight, m_place.Width(), m_place.Height() - partsHeight - height, flags);
}

namespace {

constexpr int kStyleChoiceWidth = 34;
constexpr int kStyleChoiceHeight = 28;
constexpr int kStyleChoiceGap = 4;
constexpr int kStyleBoldGap = 16;
constexpr int kStyleTickGap = 8;
// The height of the "A" of each size choice.
constexpr int kSizeMarkPixels[] = { 11, 14, 18 };

} // namespace

// Room for a digit more than the largest size, so the box's own margins and the caret after the number never scroll it.
int PresetEditPane::SizeBoxWidth(CDCHandle dc) const {
	const UiFonts& fonts = m_host->Fonts();
	const std::wstring widest = std::to_wstring(kMaxHeaderLinePercent) + L"0";
	return fonts.Px(spacing::kEditTextLeft) + TextWidth(dc, fonts.normal, widest) + fonts.Px(spacing::kEditTextRight);
}

int PresetEditPane::StylePopupWidth(CDCHandle dc) const {
	const UiFonts& fonts = m_host->Fonts();
	const int choices = 3 * fonts.Px(kStyleChoiceWidth) + 2 * fonts.Px(kStyleChoiceGap);
	const int size = fonts.Px(kStyleChoiceGap) + SizeBoxWidth(dc) + fonts.Px(kStyleChoiceGap) + TextWidth(dc, fonts.normal, L"%");
	const int bold = fonts.Px(spacing::kTickSize) + fonts.Px(kStyleTickGap) + TextWidth(dc, fonts.normal, TrW("Bold"));
	return 2 * fonts.Px(spacing::kPopupPadding) + choices + size + fonts.Px(kStyleBoldGap) + bold;
}

int PresetEditPane::ComposeStylePopup(Scene& scene, CDCHandle dc, int width) {
	const EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	const HeaderLineStyle style = m_styleLine < state.lines.size() ? state.lines[m_styleLine].style : HeaderLineStyle{};
	const int pad = fonts.Px(spacing::kPopupPadding);
	const int height = fonts.Px(kStyleChoiceHeight);
	int x = pad;
	for (size_t index = 0; index < std::size(kStyleSizes); ++index) {
		const CRect choice(x, pad, x + fonts.Px(kStyleChoiceWidth), pad + height);
		const UiButtonLook look = style.percent == kStyleSizes[index] ? UiButtonLook::On : UiButtonLook::Normal;
		const bool hot = m_stylePane.IsHot(kStyleSize, index);
		const bool pressed = m_stylePane.IsPressed(kStyleSize, index);
		const HFONT mark = m_sizeMarks[index];
		scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawUiButton(target, palette, fonts, choice, L"A", look, hot, true, mark, pressed); });
		scene.Hit(choice, kStyleSize, index, 0, true, SizeTip(kStyleSizes[index]));
		x = choice.right + fonts.Px(kStyleChoiceGap);
	}
	const CRect sizeFrame(x, pad, x + SizeBoxWidth(dc), pad + height);
	const CRect unit(sizeFrame.right + fonts.Px(kStyleChoiceGap), pad, sizeFrame.right + fonts.Px(kStyleChoiceGap) + TextWidth(dc, fonts.normal, L"%"), pad + height);
	scene.Draw([=, &fonts, &palette](CDCHandle target) {
		FillRoundRect(target, sizeFrame, fonts.Px(spacing::kSmallRadius), palette.box, palette.buttonBorder);
		DrawTextIn(target, fonts.normal, palette.text, L"%", unit, DT_SINGLELINE | DT_VCENTER);
	});
	m_sizePlace = CRect(sizeFrame.left + fonts.Px(spacing::kEditTextLeft), sizeFrame.top + (height - fonts.lineHeight) / 2,
		sizeFrame.right - fonts.Px(spacing::kEditTextRight), sizeFrame.top + (height + fonts.lineHeight) / 2);
	x = unit.right + fonts.Px(kStyleBoldGap);
	const CRect row(x, pad, width - pad, pad + height);
	const CRect square = TickSquare(fonts, x, row);
	const std::wstring name = TrW("Bold");
	const CRect label(square.right + fonts.Px(kStyleTickGap), row.top, row.right, row.bottom);
	const bool hot = m_stylePane.IsHot(kStyleBold);
	const bool bold = style.bold;
	scene.Draw([=, &fonts, &palette](CDCHandle target) {
		DrawTick(target, palette, fonts, square, bold, hot);
		DrawTextIn(target, fonts.normal, palette.text, name, label, DT_SINGLELINE | DT_VCENTER);
	});
	scene.Hit(row, kStyleBold, 0, 0, true, name);
	const int bottom = row.bottom + pad;
	DrawPopupEdge(scene, palette, width, bottom);
	return bottom;
}

// The Aa button sizes the open row's own line, also while its right end's box is picked.
void PresetEditPane::OpenStylePopup() {
	const EditorState& state = m_host->State();
	const size_t row = RowOfLine(state.lines, state.line);
	if (row >= state.lines.size() || state.lines[row].kind != PresetLineKind::Header) return;
	m_chips.ClosePopup(true);
	const UiFonts& fonts = m_host->Fonts();
	LOGFONTW face = {};
	fonts.normal.GetLogFont(&face);
	for (size_t index = 0; index < std::size(m_sizeMarks); ++index) {
		if (!m_sizeMarks[index].IsNull()) m_sizeMarks[index].DeleteObject();
		LOGFONTW mark = face;
		mark.lfHeight = -fonts.Px(kSizeMarkPixels[index]);
		m_sizeMarks[index].CreateFontIndirect(&mark);
	}
	m_styleLine = row;
	PlaceStylePopup();
	m_stylePane.ShowWindow(SW_SHOWNOACTIVATE);
	m_stylePane.Relayout();
	// Placed again at the height its layout gave it, above the button if it does not fit below.
	PlaceStylePopup();
	m_pane.Relayout();
}

void PresetEditPane::PlaceStylePopup() {
	if (m_styleButtonPlace.IsRectEmpty()) return;
	PlacePopup(m_stylePane, m_pane, m_styleButtonPlace, StylePopupWidth(CClientDC(m_pane).m_hDC), m_host->Fonts());
}

void PresetEditPane::CloseStylePopup() {
	if (!StylePopupOpen()) return;
	// A number typed in the size box stays, by Esc as well, as a pressed size does.
	const bool hadFocus = ::GetFocus() == m_sizeBox.m_hWnd;
	if (hadFocus) TakeTypedSize(true);
	m_styleLine = SIZE_MAX;
	m_closedStyle = true;
	m_closedTime = GetMessageTime();
	m_stylePane.ShowWindow(SW_HIDE);
	if (hadFocus) m_pane.SetFocus();
	// The panes below drew the popup's shadow, and nothing else repaints them on this close.
	m_stylePane.GetParent().RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
	m_pane.Relayout();
}

void PresetEditPane::CloseChipPopup(bool apply) {
	CloseStylePopup();
	m_chips.ClosePopup(apply);
}

void PresetEditPane::ShowLineSize(bool force) {
	const EditorState& state = m_host->State();
	if (m_styleLine >= state.lines.size()) return;
	if (!force && ::GetFocus() == m_sizeBox.m_hWnd) return;
	const std::wstring shown = std::to_wstring(state.lines[m_styleLine].style.percent);
	CString text;
	m_sizeBox.GetWindowText(text);
	if (shown == text.GetString()) return;
	pfc::vartoggle_t<bool> loading(m_loading, true);
	m_sizeBox.SetWindowText(shown.c_str());
}

void PresetEditPane::TakeTypedSize(bool leaving) {
	EditorState& state = m_host->State();
	if (m_styleLine >= state.lines.size() || state.lines[m_styleLine].kind != PresetLineKind::Header) return;
	BOOL valid = FALSE;
	const int typed = static_cast<int>(::GetDlgItemInt(m_stylePane, m_sizeBox.GetDlgCtrlID(), &valid, FALSE));
	// While a number is being typed ("1", "15" on the way to 150) it can lie outside the sizes. The line waits for one
	// inside them rather than flash the smallest size.
	const int percent = ClampHeaderLinePercent(typed);
	HeaderLineStyle& style = state.lines[m_styleLine].style;
	if (valid && (percent == typed || leaving) && style.percent != percent) {
		style.percent = percent;
		m_host->PresetTyped();
		m_stylePane.Relayout();
	}
	if (leaving) ShowLineSize(true);
}
