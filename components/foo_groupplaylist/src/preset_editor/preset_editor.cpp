#include "stdafx.h"

#include <helpers/atl-misc.h>
#include <helpers/DarkMode.h>
#include <uxtheme.h>

#include "preset_editor/preset_editor.h"
#include "preset_editor/preset_editor_edit.h"
#include "preset_editor/preset_editor_edit_parts.h"
#include "preset_editor/preset_editor_preview.h"
#include "preset_editor/preset_editor_sort.h"
#include "preset_editor/pattern_tools.h"
#include "view/panels.h"
#include "groups/preset_draft.h"
#include "groups/preset_store.h"
#include "resource.h"
#include "text/pattern_chips.h"
#include "language/ui_language.h"
#include "controls/ui_spacing.h"

// The preset editor's window: the preview on the left, the parts of the preset on the right, each on a card with its tabs
// on top (Playlist or Samples; the Visual or Code view), the name and "Sort order" above, OK and Cancel below.

std::string CountText(size_t count, const char* one, const char* many, const char* korean) {
	if (IsKoreanUi() && *korean) return std::to_string(count) + korean;
	if (IsKoreanUi()) return std::to_string(count) + "\xEA\xB0\x9C";
	return std::to_string(count) + " " + (count == 1 ? one : many);
}

std::vector<std::pair<std::string, bool>> LineDescriptionParts(const std::string& pattern) {
	std::vector<std::pair<std::string, bool>> parts;
	for (const PatternChip& chip : ChipsOfPattern(pattern)) {
		// Only field names are plain, so "Year Date" or "Bitrate kbps" reads as words around the field.
		if (chip.kind != PatternChip::Kind::Field) {
			if (!chip.text.empty()) parts.push_back({ chip.text, true });
			continue;
		}
		if (!chip.before.empty()) parts.push_back({ chip.before, true });
		parts.push_back({ ShortFieldName(chip.text), false });
		if (!chip.after.empty()) parts.push_back({ chip.after, true });
	}
	if (parts.empty()) parts.push_back({ Tr("(empty)"), true });
	return parts;
}

std::string LineDescription(const std::string& pattern) {
	std::string text;
	bool afterField = false;
	for (const auto& [piece, faint] : LineDescriptionParts(pattern)) {
		if (afterField && !faint) text += " \xC2\xB7 ";
		text += piece;
		afterField = !faint;
	}
	return text;
}

void OpenLine(EditorState& state, size_t line) {
	if (line >= state.lines.size()) return;
	state.line = line;
	state.imageRowPicked = false;
	if (state.lines[line].kind != PresetLineKind::Sort) state.part = PartOfKind(state.lines[line].kind);
	state.chip.reset();
}

void ShowPart(EditorState& state, EditorPart part) {
	state.part = part;
	state.line = SIZE_MAX;
	state.chip.reset();
	state.imageRowPicked = false;
}

void OpenPart(EditorState& state, EditorPart part) {
	if (part == EditorPart::Cover) {
		for (size_t index = 0; index < state.lines.size(); ++index) {
			if (state.lines[index].kind == PresetLineKind::CoverText) {
				OpenLine(state, index);
				return;
			}
		}
	}
	for (size_t index = 0; index < state.lines.size(); ++index) {
		if (PartOfKind(state.lines[index].kind) == part && RowOfLine(state.lines, index) == index) {
			OpenLine(state, index);
			return;
		}
	}
	ShowPart(state, part);
}

void PickImageRow(EditorState& state) {
	state.part = EditorPart::Cover;
	state.line = SIZE_MAX;
	state.chip.reset();
	state.imageRowPicked = true;
}

namespace {

// The editor on screen, if one is (RunPresetEditor).
HWND g_openEditor = nullptr;

// How many tracks the preview shows at most.
constexpr size_t kPreviewTracks = 60;
// How many tracks the preview fills up to with the albums after a small one.
constexpr size_t kPreviewFill = 24;

class PresetEditorDialog : public CDialogImpl<PresetEditorDialog>, private EditorHost, private ui_config_callback_impl {
public:
	enum { IDD = IDD_PRESET_EDITOR };

	explicit PresetEditorDialog(PresetEditorRequest request) : m_request(std::move(request)) {
		m_state.preset = m_request.preset;
		m_state.lines = LinesOfPreset(m_request.preset, &m_state.coverBreaks);
		// The ticks show what the preset shows: a preset without text has every text line unticked.
		m_state.imageShown = ShowsCoverImage(m_request.preset.coverDisplay);
		SetTicksOfDisplay(m_request.preset.coverDisplay, m_state.lines);
		m_state.UpdateCoverDisplay();
		m_state.code = LinesInCode(m_state.lines);
		m_opened = m_state.Edited();
	}

	BEGIN_MSG_MAP_EX(PresetEditorDialog)
		MSG_WM_INITDIALOG(OnInitDialog)
		MSG_WM_SIZE(OnSize)
		MSG_WM_GETMINMAXINFO(OnGetMinMaxInfo)
		MSG_WM_PAINT(OnPaint)
		MSG_WM_PRINTCLIENT(OnPrintClient)
		MSG_WM_ERASEBKGND(OnEraseBackground)
		MSG_WM_TIMER(OnTimer)
		MSG_WM_MOUSEMOVE(OnMouseMove)
		MSG_WM_MOUSELEAVE(OnMouseLeave)
		MSG_WM_LBUTTONDOWN(OnLButtonDown)
		// The second press of a double click is a press.
		MSG_WM_LBUTTONDBLCLK(OnLButtonDown)
		MSG_WM_LBUTTONUP(OnLButtonUp)
		MSG_WM_PARENTNOTIFY(OnParentNotify)
		MSG_WM_CLOSE(OnClose)
		MSG_WM_CTLCOLOREDIT(OnCtlColorEdit)
		COMMAND_ID_HANDLER_EX(IDOK, OnOk)
		COMMAND_ID_HANDLER_EX(IDCANCEL, OnCancel)
		COMMAND_HANDLER_EX(kCancelButton, BN_CLICKED, OnCancelButton)
		NOTIFY_CODE_HANDLER_EX(NM_CUSTOMDRAW, OnCustomDraw)
		COMMAND_CODE_HANDLER_EX(EN_CHANGE, OnEditChanged)
	END_MSG_MAP()

private:
	// Cancel is not IDCANCEL: that is Esc's, which closes the open line first and keeps an edited preset open.
	enum : int { kNameEdit = 101, kCancelButton = 102 };
	// What the mouse can press that the window draws itself: the tabs over the two cards.
	enum Footer { kNone, kVisual, kCode, kPlaylist, kSamples };

	EditorState& State() override { return m_state; }
	const UiPalette& Palette() override { return m_palette; }
	const UiFonts& Fonts() override { return m_fonts; }
	bool CodeView() override { return m_edit.CodeView(); }
	fb2k::CDarkModeHooks& DarkHooks() override { return m_dark; }

	std::vector<CRect> FloatingWindows() override {
		std::vector<CRect> places;
		for (const HWND window : { m_sort.EditorWindow(), m_edit.ChipPopupWindow(), m_sort.Editor().ChipPopupWindow() }) {
			if (!window || !::IsWindowVisible(window)) continue;
			CRect place;
			::GetWindowRect(window, place);
			places.push_back(place);
		}
		return places;
	}

	// The dark mode was switched while the window is open. The hooked edit boxes follow by themselves.
	void ui_fonts_changed() override {}
	void ui_colors_changed() override {
		if (!m_hWnd) return;
		const bool dark = fb2k::isDarkMode();
		if (dark == m_palette.dark) return;
		m_palette = MakeUiPalette(dark);
		m_splits.PaletteChanged();
		m_edit.PaletteChanged();
		m_sort.PaletteChanged();
		SelectionChanged();
		RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
	}

	bool CloseSortEditor() override {
		if (!m_sort.EditorOpen()) return false;
		m_sort.CloseEditor();
		return true;
	}

	BOOL OnInitDialog(CWindow, LPARAM) {
		g_openEditor = m_hWnd;
		m_palette = MakeUiPalette(m_dark.IsDark());
		LOGFONTW panelTrack = {};
		LOGFONTW panelHeader = {};
		PanelFonts(panelTrack, panelHeader);
		m_fonts.Create(m_hWnd, panelTrack, panelHeader);
		SetWindowText(TrW("Edit group preset").c_str());
		const DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
		CRect none;
		m_name.Create(m_hWnd, none, nullptr, style, 0, kNameEdit);
		m_name.SetFont(m_fonts.normal);
		{
			pfc::vartoggle_t<bool> loading(m_loading, true);
			uSetWindowText(m_name, m_state.preset.name.c_str());
		}
		m_preview.Create(m_hWnd, this);
		m_splits.Create(m_hWnd, this, &m_preview);
		m_edit.Create(m_hWnd, this);
		m_sort.Create(m_hWnd, this);
		// Last, so last in the Tab order. OK is the default button, which Enter presses.
		m_ok.Create(m_hWnd, none, TrW("OK").c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, IDOK);
		m_cancel.Create(m_hWnd, none, TrW("Cancel").c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, kCancelButton);
		m_ok.SetFont(m_fonts.normal);
		m_cancel.SetFont(m_fonts.normal);
		// The name's edit box takes the box's colour from the dark mode hooks, so it fills the box drawn around it. The
		// hooks use it only while dark, so it is the dark box's colour even when the window opens light.
		m_dark.AddDialog(*this, MakeUiPalette(true).box);
		m_dark.AddControls(*this);
		std::vector<HWND> panes = { m_preview.Window(), m_splits.Window(), m_sort.Window() };
		for (const PresetEditPane* edit : { &m_edit, &m_sort.Editor() }) {
			for (const HWND pane : edit->Windows()) {
				if (pane) panes.push_back(pane);
			}
		}
		for (const HWND pane : panes) m_dark.AddGeneric(pane);
		for (const HWND edit : m_edit.EditBoxes()) m_dark.AddEditBox(edit);
		for (const HWND edit : m_sort.EditBoxes()) m_dark.AddEditBox(edit);

		m_state.playlistTracks = PreviewTracksAroundFocus(m_state.Edited(), kPreviewTracks, kPreviewFill);
		m_state.showSamples = m_state.playlistTracks.empty();
		m_labelScan.TakePlaylist();
		m_state.preview = BuildPreview(m_state.PreviewSource(), m_state.Edited(), m_state.lines);
		ShowPart(m_state, m_request.coverOpen ? EditorPart::Cover : EditorPart::Header);

		MONITORINFO monitor = { sizeof(monitor) };
		GetMonitorInfo(MonitorFromWindow(GetParent().m_hWnd ? GetParent().m_hWnd : m_hWnd, MONITOR_DEFAULTTONEAREST), &monitor);
		const CRect work(monitor.rcWork);
		const int width = (std::min)(m_fonts.Px(1240), work.Width() * 95 / 100);
		const int height = (std::min)(m_fonts.Px(880), work.Height() * 92 / 100);
		SetWindowPos(nullptr, work.left + (work.Width() - width) / 2, work.top + (work.Height() - height) / 2, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
		if (m_request.savedName.empty()) {
			m_name.SetFocus();
			m_name.SetSel(0, -1);
			return FALSE;
		}
		return TRUE;
	}

	void OnGetMinMaxInfo(LPMINMAXINFO info) {
		info->ptMinTrackSize = CPoint(m_fonts.Px(900), m_fonts.Px(560));
	}

	int TopBarHeight() const { return m_fonts.Px(56); }
	// The row on the grey under the top bar that holds the tabs; the two cards stand right under it.
	int TabRowTop() const { return TopBarHeight() + m_fonts.Px(spacing::kPageInset); }
	int CardTop() const { return TabRowTop() + m_fonts.Px(spacing::kBarControlHeight); }
	int CardBottom(int height) const { return height - FooterHeight() - m_fonts.Px(spacing::kPageInset); }
	int FooterHeight() const { return m_fonts.Px(58); }
	int EditPaneWidth() const { return m_fonts.Px(530); }
	int Split(int width) const { return width - EditPaneWidth(); }
	// The window draws the cards and their top and bottom edges; the panes lie on them inside those edges.
	void OnSize(UINT, CSize size) {
		const int top = CardTop() + 1;
		const int bottom = CardBottom(size.cy) - 1;
		const int split = Split(size.cx);
		CWindow(m_preview.Window()).SetWindowPos(nullptr, 0, top, split, bottom - top, SWP_NOZORDER | SWP_NOACTIVATE);
		m_edit.Place(CRect(split, top, size.cx, bottom));
		LayoutTopBar();
		m_ok.SetWindowPos(nullptr, FooterButton(false), SWP_NOZORDER | SWP_NOACTIVATE);
		m_cancel.SetWindowPos(nullptr, FooterButton(true), SWP_NOZORDER | SWP_NOACTIVATE);
		Invalidate();
	}

	// The top bar holds what the preset saves: the name on the left, in a box drawn around its edit control, and "Sort
	// order" at the right end. Below it, each card's tabs stand from the card's left edge, and "3 splits ›" over the right
	// end of the preview's card.
	void LayoutTopBar() {
		CClientDC dc(m_hWnd);
		const int margin = m_fonts.Px(spacing::kWindowMargin);
		// Above the line the bar ends in.
		const int barHeight = TopBarHeight() - 1;
		const int boxHeight = m_fonts.Px(spacing::kEditBoxHeight);
		const int boxTop = (barHeight - boxHeight) / 2;
		int x = margin + TextWidth(dc.m_hDC, m_fonts.normal, TrW("Name")) + m_fonts.Px(spacing::kLabelGap);
		m_nameBox = CRect(x, boxTop, x + m_fonts.Px(240), boxTop + boxHeight);
		const auto inner = [&](const CRect& box) {
			return CRect(box.left + m_fonts.Px(spacing::kNameTextLeft), box.top + (boxHeight - m_fonts.lineHeight) / 2, box.right - m_fonts.Px(spacing::kNameTextRight), box.top + (boxHeight + m_fonts.lineHeight) / 2);
		};
		m_name.SetWindowPos(nullptr, inner(m_nameBox), SWP_NOZORDER | SWP_NOACTIVATE);
		CRect client;
		GetClientRect(client);
		m_sort.Place(client.right - margin, 0, barHeight, m_nameBox.right + m_fonts.Px(16));
		const int tabTop = TabRowTop();
		const int tabBottom = CardTop();
		const auto row = [&](CRect& first, CRect& second, int left, const edit_parts::Tab& firstTab, const edit_parts::Tab& secondTab) {
			first = CRect(left, tabTop, left + edit_parts::TabWidth(dc.m_hDC, m_fonts, firstTab), tabBottom);
			// One column shared, so their edges make one line.
			second = CRect(first.right - 1, tabTop, first.right + edit_parts::TabWidth(dc.m_hDC, m_fonts, secondTab), tabBottom);
		};
		row(m_switchVisual, m_switchCode, m_edit.CardRect().left, edit_parts::ViewTab(m_fonts, false), edit_parts::ViewTab(m_fonts, true));
		row(m_switchPlaylist, m_switchSamples, m_preview.CardRect().left, SourceTab(false), SourceTab(true));
		m_splits.Place(m_preview.CardRect().right, tabTop);
		// Down to the cards' top edge, which the tab in use opens.
		InvalidateRect(CRect(client.left, client.top, client.right, tabBottom + 1), FALSE);
	}

	// OK, then Cancel at the right end of the footer.
	CRect FooterButton(bool cancel) const {
		CRect client;
		GetClientRect(client);
		const int margin = m_fonts.Px(spacing::kWindowMargin);
		const int width = m_fonts.Px(84);
		const int height = m_fonts.Px(spacing::kBarControlHeight);
		const int top = client.bottom - FooterHeight() + (FooterHeight() - height) / 2;
		const int right = cancel ? client.right - margin : client.right - margin - width - m_fonts.Px(8);
		return CRect(right - width, top, right, top + height);
	}

	BOOL OnEraseBackground(CDCHandle) { return TRUE; }

	void OnPaint(CDCHandle) {
		CPaintDC paint(m_hWnd);
		CRect client;
		GetClientRect(client);
		CMemoryDC dc(paint, client);
		Draw(dc.m_hDC);
	}

	// The window drawn into another DC: behind the panes that lie on its cards (CanvasPane::Owner::CanvasShape), and for
	// PrintWindow.
	void OnPrintClient(CDCHandle dc, UINT) {
		Draw(dc);
	}

	void Draw(CDCHandle dc) {
		CRect client;
		GetClientRect(client);
		const UiPalette& palette = m_palette;
		dc.FillSolidRect(client, palette.page);
		const int margin = m_fonts.Px(spacing::kWindowMargin);
		const CRect bar(client.left, client.top, client.right, client.top + TopBarHeight());
		dc.FillSolidRect(bar, palette.box);
		dc.FillSolidRect(CRect(bar.left, bar.bottom - 1, bar.right, bar.bottom), palette.border);
		const std::wstring name = TrW("Name");
		DrawTextIn(dc.m_hDC, m_fonts.normal, palette.text, name, CRect(m_nameBox.left - m_fonts.Px(spacing::kLabelGap) - TextWidth(dc.m_hDC, m_fonts.normal, name), m_nameBox.top, m_nameBox.left, m_nameBox.bottom), DT_SINGLELINE | DT_VCENTER);
		FillRoundRect(dc.m_hDC, m_nameBox, m_fonts.Px(spacing::kRadius), palette.box, palette.border);
		// The cards, then their tabs on them.
		edit_parts::DrawCard(dc.m_hDC, palette, m_fonts, m_preview.CardRect(), palette.box);
		edit_parts::DrawCard(dc.m_hDC, palette, m_fonts, m_edit.CardRect(), palette.box);
		const auto tabs = [&](const CRect& first, const CRect& second, const edit_parts::Tab& firstTab, const edit_parts::Tab& secondTab, bool secondOn, Footer firstKey, Footer secondKey) {
			const CRect places[2] = { first, second };
			const edit_parts::Tab labels[2] = { firstTab, secondTab };
			edit_parts::DrawTabs(dc.m_hDC, palette, m_fonts, places, labels, secondOn ? 1 : 0, m_hotFooter == firstKey ? 0 : m_hotFooter == secondKey ? 1 : -1,
			                     FooterPressed(firstKey) ? 0 : FooterPressed(secondKey) ? 1 : -1);
		};
		tabs(m_switchVisual, m_switchCode, edit_parts::ViewTab(m_fonts, false), edit_parts::ViewTab(m_fonts, true), m_edit.CodeView(), kVisual, kCode);
		tabs(m_switchPlaylist, m_switchSamples, SourceTab(false), SourceTab(true), m_state.showSamples, kPlaylist, kSamples);
		const CRect footer(client.left, client.bottom - FooterHeight(), client.right, client.bottom);
		dc.FillSolidRect(footer, palette.box);
		dc.FillSolidRect(CRect(footer.left, footer.top, footer.right, footer.top + 1), palette.border);
		edit_parts::DrawFloatingShadows(*this, m_hWnd, dc.m_hDC);
	}

	// OK and Cancel are Windows buttons the window draws as its other buttons, the default one (the one Enter presses)
	// filled. Their corners show the footer (WM_PRINTCLIENT). Custom draw does not tell which is the default: that comes
	// from the button's style, which the dialog manager moves to the button that has the focus and back to OK.
	LRESULT OnCustomDraw(LPNMHDR header) {
		if (header->hwndFrom != m_ok.m_hWnd && header->hwndFrom != m_cancel.m_hWnd) {
			SetMsgHandled(FALSE);
			return CDRF_DODEFAULT;
		}
		const NMCUSTOMDRAW& draw = *reinterpret_cast<const NMCUSTOMDRAW*>(header);
		if (draw.dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
		CDCHandle dc(draw.hdc);
		const CRect rect(draw.rc);
		::DrawThemeParentBackground(header->hwndFrom, dc, rect);
		CButton button(header->hwndFrom);
		const bool isDefault = (button.GetButtonStyle() & BS_TYPEMASK) == BS_DEFPUSHBUTTON;
		std::wstring text(static_cast<size_t>(button.GetWindowTextLength()) + 1, L'\0');
		text.resize(static_cast<size_t>(::GetWindowTextW(button, text.data(), static_cast<int>(text.size()))));
		const UINT state = draw.uItemState;
		DrawUiButton(dc, m_palette, m_fonts, rect, text, isDefault ? UiButtonLook::On : UiButtonLook::Normal, (state & CDIS_HOT) != 0,
		             (state & CDIS_DISABLED) == 0, nullptr, (state & CDIS_SELECTED) != 0);
		if ((state & CDIS_FOCUS) && (state & CDIS_SHOWKEYBOARDCUES)) {
			// Inside the rounded corners, where the edge runs straight.
			CRect focus = rect;
			focus.DeflateRect(m_fonts.Px(spacing::kRadius), m_fonts.Px(spacing::kRadius));
			dc.DrawFocusRect(focus);
		}
		return CDRF_SKIPDEFAULT;
	}

	bool FooterPressed(Footer which) const {
		return m_footerPress.LooksPressed(which, m_hotFooter == kNone ? std::nullopt : std::optional<Footer>(m_hotFooter));
	}

	Footer FooterAt(CPoint point) const {
		if (m_switchVisual.PtInRect(point)) return kVisual;
		if (m_switchCode.PtInRect(point)) return kCode;
		if (m_switchPlaylist.PtInRect(point)) return kPlaylist;
		if (m_switchSamples.PtInRect(point)) return kSamples;
		return kNone;
	}

	void OnMouseMove(UINT flags, CPoint point) {
		if (!m_trackingLeave) {
			TRACKMOUSEEVENT track = { sizeof(track), TME_LEAVE, m_hWnd, 0 };
			m_trackingLeave = TrackMouseEvent(&track) != FALSE;
		}
		// The window does not hold the mouse while a button is pressed, so a release outside it ends the press here.
		if ((flags & MK_LBUTTON) == 0) m_footerPress.End();
		const Footer hot = FooterAt(point);
		if (hot == m_hotFooter) return;
		m_hotFooter = hot;
		Invalidate(FALSE);
	}

	void OnMouseLeave() {
		m_trackingLeave = false;
		if (m_hotFooter == kNone) return;
		m_hotFooter = kNone;
		Invalidate(FALSE);
	}

	// A press outside a chip's popup closes it, keeping what was typed; a press outside the editor under "Sort order"
	// closes that (PressedAt). A press on a pane or a window on a pane comes as WM_PARENTNOTIFY.
	void OnLButtonDown(UINT, CPoint point) {
		const Footer pressed = FooterAt(point);
		m_footerPress.Press(pressed == kNone ? std::nullopt : std::optional<Footer>(pressed));
		if (pressed != kNone) Invalidate(FALSE);
		ClientToScreen(&point);
		PressedAt(point);
	}

	void OnParentNotify(UINT message, UINT, LPARAM) {
		if (message == WM_LBUTTONDOWN) PressedAt(CPoint(GetMessagePos()));
	}

	void PressedAt(CPoint screen) {
		for (PresetEditPane* edit : { &m_edit, &m_sort.Editor() }) {
			if (!edit->ChipTextHasPoint(screen)) edit->EndChipText(true);
		}
		for (PresetEditPane* edit : { &m_edit, &m_sort.Editor() }) {
			if (!edit->ChipPopupOpen()) continue;
			CRect popup;
			::GetWindowRect(edit->ChipPopupWindow(), popup);
			if (!popup.PtInRect(screen)) edit->CloseChipPopup(true);
		}
		if (m_sort.EditorOpen() && m_sort.OutsideOf(screen)) m_sort.CloseEditor();
	}

	// False when none was open.
	bool CloseChipPopups(bool apply) {
		bool closed = false;
		for (PresetEditPane* edit : { &m_edit, &m_sort.Editor() }) {
			if (!edit->ChipPopupOpen()) continue;
			edit->CloseChipPopup(apply);
			closed = true;
		}
		return closed;
	}

	// A button acts when pressed and released on it, not on a release alone (such as after a press that closed a list).
	void OnLButtonUp(UINT, CPoint point) {
		const Footer pressed = m_footerPress.Pressed().value_or(kNone);
		m_footerPress.End();
		if (pressed != kNone) Invalidate(FALSE);
		if (FooterAt(point) != pressed) return;
		switch (pressed) {
		case kVisual: m_edit.SetCodeView(false); break;
		case kCode: m_edit.SetCodeView(true); break;
		case kPlaylist: ShowSamples(false); break;
		case kSamples: ShowSamples(true); break;
		default: break;
		}
	}

	HBRUSH OnCtlColorEdit(CDCHandle dc, CEdit) {
		if (m_editBrushColor != m_palette.box) {
			if (!m_editBrush.IsNull()) m_editBrush.DeleteObject();
			m_editBrush.CreateSolidBrush(m_palette.box);
			m_editBrushColor = m_palette.box;
		}
		dc.SetTextColor(m_palette.text);
		dc.SetBkColor(m_palette.box);
		return m_editBrush;
	}

	void OnEditChanged(UINT, int id, CWindow control) {
		if (m_loading) return;
		pfc::string8 text;
		uGetWindowText(control, text);
		if (id == kNameEdit) m_state.preset.name = text.c_str();
	}

	// ---- EditorHost ----

	// The panels change only when OK saves.
	void PresetChanged() override {
		m_state.UpdateCoverDisplay();
		RebuildPreview();
		m_sort.Relayout();
	}

	void PresetTyped() override {
		m_state.UpdateCoverDisplay();
		m_preview.Relayout();
		m_edit.Relayout();
		LayoutTopBar();
		m_sort.Relayout();
		// The preview formats its tracks again, so typing waits for a pause.
		SetTimer(kPreviewTimer, kPreviewDelayMs);
	}

	void SelectionChanged() override {
		AskLabelRows();
		m_preview.Relayout();
		m_edit.Relayout();
		LayoutTopBar();
		m_sort.Relayout();
	}

	static edit_parts::Tab SourceTab(bool samples) { return { TrW(samples ? "Samples" : "Playlist"), std::wstring() }; }

	void ShowSamples(bool samples) {
		if (m_state.showSamples == samples) return;
		m_state.showSamples = samples;
		m_state.labelRowsInPlaylist.reset();
		RebuildPreview();
		m_preview.ScrollToTop();
		Invalidate(FALSE);
	}

	void RebuildPreview() {
		KillTimer(kPreviewTimer);
		m_state.preview = BuildPreview(m_state.PreviewSource(), m_state.Edited(), m_state.lines);
		AskLabelRows();
		m_preview.Relayout();
		m_edit.Relayout();
		LayoutTopBar();
	}

	// Whether the rest of the playlist has a label row is asked only with the Labels row part picked and none in the
	// preview, for "No label rows in this playlist". The answer comes from a worker thread; until then the sentence waits.
	bool LabelRowsAsked() const {
		// The samples are all there is: what the preview shows is the whole answer.
		return !m_state.showSamples && m_state.part == EditorPart::Label && CountOfKind(m_state.lines, PresetLineKind::Label) > 0 && m_state.preview.empty.empty() && !m_state.preview.labelRowShown;
	}

	void AskLabelRows() {
		if (!LabelRowsAsked()) return;
		m_state.labelRowsInPlaylist = m_labelScan.Answer(m_state.Edited(), m_state.lines, [this] {
			if (!LabelRowsAsked()) return;
			AskLabelRows();
			m_preview.LabelAnswerArrived();
		});
	}

	void OnTimer(UINT_PTR timer) {
		if (timer != kPreviewTimer) {
			SetMsgHandled(FALSE);
			return;
		}
		RebuildPreview();
	}

	// ---- OK and Cancel ----

	// Enter in a chip's popup or a text chip only keeps what was typed there; the window stays. So it does on a bad name.
	void OnOk(UINT, int, CWindow) {
		if (CloseChipPopups(true)) return;
		if (m_edit.EndChipText(true) || m_sort.Editor().EndChipText(true)) return;
		KillTimer(kPreviewTimer);
		const std::string trimmed = TrimmedPresetName(m_state.preset.name);
		if (trimmed != m_state.preset.name) {
			m_state.preset.name = trimmed;
			pfc::vartoggle_t<bool> loading(m_loading, true);
			uSetWindowText(m_name, trimmed.c_str());
		}
		const std::string problem = m_request.checkName(m_state.preset.name);
		if (!problem.empty()) {
			MessageBox(Wide(problem).c_str(), TrW("Edit group preset").c_str(), MB_OK | MB_ICONWARNING);
			m_name.SetFocus();
			m_name.SetSel(0, -1);
			return;
		}
		m_request.save(m_state.Edited());
		EndDialog(IDOK);
	}

	// Esc ends the first of these there is: a drag (the pane that holds the mouse lets it go: CanvasPane, Mouse::Cancel), a
	// chip's popup or text box (the chip stays as it was), the editor under "Sort order", the open line of the Visual view.
	// Then the window, but only while nothing was changed, so a stray Esc does not throw edits away. Cancel and the
	// window's × always close it.
	void OnCancel(UINT, int, CWindow) {
		if (const HWND capture = ::GetCapture(); capture && ::IsChild(m_hWnd, capture)) {
			::ReleaseCapture();
			return;
		}
		if (CloseChipPopups(false)) return;
		if (m_edit.EndChipText(false) || m_sort.Editor().EndChipText(false)) return;
		if (m_sort.EditorOpen()) {
			m_sort.CloseEditor();
			return;
		}
		if (m_edit.CloseOpenLine()) return;
		if (m_state.Edited() != m_opened) return;
		EndDialog(IDCANCEL);
	}

	void OnCancelButton(UINT, int, CWindow) {
		EndDialog(IDCANCEL);
	}

	void OnClose() {
		EndDialog(IDCANCEL);
	}

	static constexpr UINT_PTR kPreviewTimer = 1;
	static constexpr UINT kPreviewDelayMs = 200;
	PresetEditorRequest m_request;
	EditorState m_state;
	// The preset as the window opened with it (OnCancel).
	GroupPreset m_opened;
	UiPalette m_palette{};
	UiFonts m_fonts;
	CEdit m_name;
	CRect m_nameBox;
	CButton m_ok, m_cancel;
	CRect m_switchVisual, m_switchCode, m_switchPlaylist, m_switchSamples;
	PresetPreviewPane m_preview;
	SplitsButton m_splits;
	PresetEditPane m_edit;
	SortBar m_sort;
	LabelRowScan m_labelScan;
	Footer m_hotFooter = kNone;
	PressState<Footer> m_footerPress;
	bool m_trackingLeave = false;
	// True while the window itself writes to the edit boxes.
	bool m_loading = false;
	CBrush m_editBrush;
	COLORREF m_editBrushColor = CLR_INVALID;
	fb2k::CDarkModeHooks m_dark;
};

} // namespace

// One editor at a time: the editor is modal over Preferences only, so a right-click on a panel's cover text can still
// ask for one (a posted message reaches the disabled page). That brings the open editor to the front instead.
bool RunPresetEditor(HWND parent, PresetEditorRequest request) {
	if (g_openEditor) {
		if (::IsWindow(g_openEditor)) ::SetForegroundWindow(g_openEditor);
		return false;
	}
	PresetEditorDialog dialog(std::move(request));
	const bool saved = dialog.DoModal(parent) == IDOK;
	g_openEditor = nullptr;
	return saved;
}
