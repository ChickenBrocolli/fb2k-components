#include "stdafx.h"

#include "preset_editor/preset_editor_sort.h"
#include "preset_editor/preset_editor_edit_parts.h"
#include "language/ui_language.h"
#include "controls/ui_spacing.h"

using namespace edit_parts;

namespace {

enum SortAction {
	kSortLabel = 1,
	kSortChip,
};

std::wstring SortTip() { return TrW("The order used by Sort playlist by this preset"); }

// The room of the triangle at the chip's right end, which says a press opens it.
int ArrowWidth(const UiFonts& fonts) { return fonts.Px(spacing::kDropChipArrowWidth); }

} // namespace

void SortBar::Create(HWND parent, EditorHost* host) {
	m_host = host;
	m_pane.Create(parent, this);
	m_pane.SetTipLook(EditorTipLook(host->Fonts(), host->Palette()));
	m_editor.Create(parent, host, true);
}

size_t SortBar::SortLine() const {
	const EditorState& state = m_host->State();
	for (size_t index = 0; index < state.lines.size(); ++index) {
		if (state.lines[index].kind == PresetLineKind::Sort) return index;
	}
	return SIZE_MAX;
}

int SortBar::Width(CDCHandle dc) const {
	const EditorState& state = m_host->State();
	const UiFonts& fonts = m_host->Fonts();
	const size_t line = SortLine();
	if (line == SIZE_MAX) return 0;
	const int label = TextWidth(dc, fonts.normal, TrW("Sort order")) + fonts.Px(spacing::kLabelGap);
	const int chip = TextWidth(dc, fonts.normal, Wide(LineDescription(state.lines[line].pattern))) + fonts.Px(spacing::kDropChipPadding) + ArrowWidth(fonts);
	return label + (std::min)(chip, fonts.Px(280));
}

void SortBar::Place(int right, int top, int bottom, int leftmost) {
	if (!m_pane.m_hWnd) return;
	CClientDC dc(m_pane);
	const int width = (std::max)(0, (std::min)(Width(dc.m_hDC), right - leftmost));
	m_pane.SetWindowPos(nullptr, right - width, top, width, bottom - top, SWP_NOZORDER | SWP_NOACTIVATE);
	m_pane.Relayout();
	if (EditorOpen()) PlaceEditor();
}

void SortBar::PaletteChanged() {
	m_pane.SetTipLook(EditorTipLook(m_host->Fonts(), m_host->Palette()));
	m_editor.PaletteChanged();
}

void SortBar::Relayout() {
	m_pane.Relayout();
	if (EditorOpen()) m_editor.Relayout();
}

COLORREF SortBar::CanvasBackground(CanvasPane&) {
	return m_host->Palette().box;
}

// "Sort order" and the chip, centred in the bar's height.
int SortBar::ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) {
	const EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	m_chip = CRect();
	const size_t line = SortLine();
	if (line == SIZE_MAX) return 0;
	const int height = pane.ClientHeight();
	const std::wstring label = TrW("Sort order");
	const CRect labelPlace(0, 0, TextWidth(dc, fonts.normal, label), height);
	scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawTextIn(target, fonts.normal, palette.text, label, labelPlace, DT_SINGLELINE | DT_VCENTER); });
	scene.Hit(labelPlace, kSortLabel, 0, 0, false, SortTip());
	const int left = labelPlace.right + fonts.Px(spacing::kLabelGap);

	// The chip, as the cover unit's: grey with a darker ring while its editor is open, a triangle at its right end.
	const std::wstring text = Wide(LineDescription(state.lines[line].pattern));
	const int chipHeight = fonts.Px(spacing::kEditBoxHeight);
	m_chip = CRect(left, (height - chipHeight) / 2, width, (height + chipHeight) / 2);
	const CRect chip = m_chip;
	const bool open = EditorOpen();
	const bool hot = pane.IsHot(kSortChip);
	const int arrowWidth = ArrowWidth(fonts);
	scene.Draw([=, &fonts, &palette](CDCHandle target) {
		FillRoundRect(target, chip, fonts.Px(spacing::kRadius), hot ? BlendColor(palette.fieldChip, palette.text, 0.94) : palette.fieldChip, open ? palette.chipSelected : palette.fieldChipBorder, false, open ? fonts.Px(spacing::kFocusBorder) : 1);
		const CRect arrow(chip.right - arrowWidth - fonts.Px(spacing::kDropChipArrowInset), chip.top, chip.right - fonts.Px(spacing::kDropChipArrowInset), chip.bottom);
		DrawTextIn(target, fonts.normal, palette.text, text, CRect(chip.left + fonts.Px(spacing::kDropChipTextLeft), chip.top, arrow.left, chip.bottom), DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
		DrawDownTriangle(target, arrow, fonts.Px(spacing::kDropChipTriangle), palette.muted);
	});
	scene.Hit(chip, kSortChip, 0, 0, true, SortTip());
	return height;
}

void SortBar::CanvasOverlay(CanvasPane& pane, CDCHandle dc) {
	DrawFloatingShadows(*m_host, pane, dc);
}

void SortBar::CanvasMouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint, const SceneHit* hit) {
	if (event != CanvasPane::Mouse::Up || !hit || !pane.IsClick()) return;
	if (hit->action != kSortChip) return;
	if (EditorOpen()) CloseEditor();
	else OpenEditor();
}

bool SortBar::EditorOpen() const {
	return m_editor.Window() && CWindow(m_editor.Window()).IsWindowVisible();
}

// The sort line opens in the small editor; the line open in the right pane comes back when it closes.
void SortBar::OpenEditor() {
	EditorState& state = m_host->State();
	const size_t line = SortLine();
	if (line == SIZE_MAX) return;
	m_lineBefore = state.line;
	m_imageBefore = state.imageRowPicked;
	OpenLine(state, line);
	PlaceEditor();
	CWindow(m_editor.Window()).SetWindowPos(HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
	m_host->SelectionChanged();
	::SetFocus(m_editor.Window());
}

void SortBar::CloseEditor() {
	if (!EditorOpen()) return;
	m_editor.CloseChipPopup(true);
	const HWND focus = ::GetFocus();
	const bool hadFocus = focus && (focus == m_editor.Window() || ::IsChild(m_editor.Window(), focus));
	CWindow(m_editor.Window()).ShowWindow(SW_HIDE);
	EditorState& state = m_host->State();
	if (state.line == SortLine()) {
		const bool backInPart = m_lineBefore < state.lines.size() && state.lines[m_lineBefore].kind != PresetLineKind::Sort && PartOfKind(state.lines[m_lineBefore].kind) == state.part;
		if (backInPart) OpenLine(state, m_lineBefore);
		else if (m_imageBefore && state.part == EditorPart::Cover) PickImageRow(state);
		else ShowPart(state, state.part);
	}
	m_lineBefore = SIZE_MAX;
	if (hadFocus) m_pane.SetFocus();
	m_host->SelectionChanged();
}

// Right under the chip, its right edge with the chip's, within the window.
void SortBar::PlaceEditor() {
	const UiFonts& fonts = m_host->Fonts();
	const CWindow parent = m_pane.GetParent();
	CRect client;
	parent.GetClientRect(client);
	CRect chip = m_chip;
	m_pane.MapWindowPoints(parent, chip);
	const int margin = fonts.Px(spacing::kPopupMargin);
	const int width = (std::min)(fonts.Px(spacing::kSortPopupWidth), client.Width() - 2 * margin);
	const int left = (std::max)(static_cast<int>(client.left) + margin, (std::min)(static_cast<int>(chip.right), static_cast<int>(client.right) - margin) - width);
	CRect window;
	CWindow(m_editor.Window()).GetWindowRect(window);
	const int height = window.Height() > 20 ? window.Height() : fonts.Px(spacing::kPopupStartHeight);
	CWindow(m_editor.Window()).SetWindowPos(nullptr, left, chip.bottom + fonts.Px(spacing::kSortPopupOffset), width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

bool SortBar::OutsideOf(CPoint point) const {
	for (const HWND window : { m_pane.m_hWnd, m_editor.Window(), m_editor.ChipPopupWindow() }) {
		if (!window || !CWindow(window).IsWindowVisible()) continue;
		CRect place;
		CWindow(window).GetWindowRect(place);
		if (place.PtInRect(point)) return false;
	}
	return true;
}
