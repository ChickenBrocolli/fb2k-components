#include "stdafx.h"

#include "preset_editor/preset_editor_edit.h"
#include "preset_editor/preset_editor_edit_parts.h"
#include "controls/popup_parts.h"

// The edit pane's edit boxes and the changes to the lines, with the chip editor's changes to their patterns.

using namespace edit_parts;

std::string* PresetEditPane::PatternOf(size_t line) {
	EditorState& state = m_host->State();
	return line < state.lines.size() ? &state.lines[line].pattern : nullptr;
}

bool PresetEditPane::FieldDiffers(size_t line, const std::string& field) {
	const EditorState& state = m_host->State();
	return line < state.lines.size() && SplitsPerTrack(field, state.lines[line]);
}

void PresetEditPane::ChipsChanged(bool typed) {
	if (typed) m_host->PresetTyped();
	else m_host->PresetChanged();
}

void PresetEditPane::ChipsPutIn(size_t line, std::optional<size_t> chip) {
	OpenForChip(line);
	m_host->State().chip = chip;
	m_host->PresetChanged();
}

void PresetEditPane::OpenForChip(size_t line) {
	EditorState& state = m_host->State();
	OpenLine(state, line);
	// The open row is taller than the closed one under the chip, and the row open before is closed now.
	state.showSelection = true;
}

OpenSpot PresetEditPane::OpenNow() {
	const EditorState& state = m_host->State();
	return { state.line, state.chip, state.imageRowPicked };
}

void PresetEditPane::OpenForDrag(size_t line) {
	OpenForChip(line);
	m_host->SelectionChanged();
}

// A drag stays in one part, so the part is still the one it was.
void PresetEditPane::OpenAgain(const OpenSpot& before) {
	EditorState& state = m_host->State();
	state.line = before.line;
	state.chip = before.chip;
	state.imageRowPicked = before.imageRow;
	m_host->SelectionChanged();
}

void PresetEditPane::PickLine(size_t line, std::optional<size_t> chip) {
	EditorState& state = m_host->State();
	OpenLine(state, line);
	state.chip = chip;
	m_host->SelectionChanged();
}

void PresetEditPane::InsertCode(const std::string& code) {
	m_code.SetFocus();
	m_code.ReplaceSel(Wide(code).c_str(), TRUE);
}

void PresetEditPane::MoveLine(size_t from, size_t before) {
	EditorState& state = m_host->State();
	if (!CanMoveLine(state.lines, from, before)) return;
	const size_t span = LinesMovedWith(state.lines, from);
	// Where each line was, moved along with the lines, to find the open line again.
	std::vector<size_t> was(state.lines.size());
	for (size_t index = 0; index < was.size(); ++index) was[index] = index;
	MoveItems(state.lines, from, span, before);
	MoveItems(state.code, from, span, before);
	MoveItems(was, from, span, before);
	if (const auto open = std::find(was.begin(), was.end(), state.line); open != was.end()) state.line = static_cast<size_t>(open - was.begin());
	m_seenOpenLine = state.line;
	// The box with the cursor holds another line now: the cursor goes to the box the open line moved to.
	if (m_focusedLine) {
		m_focusedLine = state.line;
		m_focusOpenLine = m_codeView;
	}
	m_host->PresetChanged();
}

void PresetEditPane::AddLine(PresetLineKind kind) {
	EditorState& state = m_host->State();
	const size_t place = PlaceForNewLine(state.lines, kind);
	const std::vector<PresetLine> added = NewLinesOfKind(kind);
	state.lines.insert(state.lines.begin() + static_cast<std::ptrdiff_t>(place), added.begin(), added.end());
	state.code.insert(state.code.begin() + static_cast<std::ptrdiff_t>(place), added.size(), false);
	OpenLine(state, place);
	m_host->PresetChanged();
}

void PresetEditPane::CanvasPlaced(CanvasPane& pane) {
	if (&pane == &m_palette) return;
	if (&pane == &m_stylePane) {
		pane.PlaceChild(m_sizeBox, m_sizePlace, !m_sizePlace.IsRectEmpty());
		ShowLineSize(false);
		FitPopup(pane);
		return;
	}
	LoadEdits();
	if (!m_popup) PlaceLineEdits();
	if (!m_popup) ShowSelection();
	// A scroll moves the lines under a row being dragged.
	AimRowDrop();
	pane.PlaceChild(m_code, m_codePlace, !m_codePlace.IsRectEmpty());
	m_chips.Placed();
	// The size and bold popup stays under its line's Aa button as the lines scroll or the window changes size, and closes
	// once that button is gone or another line's.
	if (StylePopupOpen()) {
		if (m_styleButtonPlace.IsRectEmpty() || m_styleLine != RowOfLine(m_host->State().lines, m_host->State().line)) CloseStylePopup();
		else PlaceStylePopup();
	}
	// The editor under "Sort order" is as tall as what it holds.
	if (m_popup) FitPopup(pane);
}

// Brings the open line or the Image row into view when EditorState::showSelection asks for it. The Code view brings the
// box that takes the cursor into view by itself.
void PresetEditPane::ShowSelection() {
	EditorState& state = m_host->State();
	if (!state.showSelection) return;
	state.showSelection = false;
	if (m_codeView) return;
	if (state.imageRowPicked) {
		if (!m_imageRowPlace.IsRectEmpty()) m_pane.ScrollToShow(m_imageRowPlace);
		return;
	}
	const size_t row = RowOfLine(state.lines, state.line);
	for (const auto& [index, place] : m_rowPlaces) {
		if (index != row) continue;
		m_pane.ScrollToShow(place);
		// Of a row taller than the pane that shows the top; a right end's box stands at the bottom.
		if (state.line != row && !m_chips.PickedBox().IsRectEmpty()) m_pane.ScrollToShow(CRect(place.left, m_chips.PickedBox().top, place.right, place.bottom));
		return;
	}
}

void PresetEditPane::LoadEdits() {
	const EditorState& state = m_host->State();
	// The pane lays out once while it is made, before its boxes are.
	if (state.line >= state.lines.size() || !m_code.m_hWnd) return;
	const std::string& pattern = state.lines[state.line].pattern;
	if (pattern != m_codeText) {
		pfc::vartoggle_t<bool> loading(m_loading, true);
		m_codeText = pattern;
		uSetWindowText(m_code, pattern.c_str());
	}
	m_chips.LoadText();
}

void PresetEditPane::CanvasCommand(CanvasPane& pane, UINT code, int, HWND control) {
	if (&pane == &m_stylePane) {
		if (code == EN_CHANGE && !m_loading) TakeTypedSize(false);
		if (code != EN_KILLFOCUS) return;
		TakeTypedSize(true);
		if (StylePopupOpen() && FocusLeftPopup(m_stylePane)) CloseStylePopup();
		return;
	}
	if (control == m_syntaxLink.m_hWnd) {
		if (code == BN_CLICKED) standard_commands::main_titleformat_help();
		return;
	}
	if (code == EN_SETFOCUS || code == EN_KILLFOCUS) NoteCaretBox(code, control);
	if (LineEditCommand(code, control)) return;
	if (NameEditCommand(code, control)) return;
	if (m_chips.Command(code, control)) return;
	EditorState& state = m_host->State();
	if (code != EN_CHANGE || m_loading) return;
	if (state.line >= state.lines.size()) return;
	if (control == m_code.m_hWnd) {
		m_codeText = CodeBoxPattern(m_code);
		state.lines[state.line].pattern = m_codeText;
		m_host->PresetTyped();
	}
}

// While typing, the red line under a box with a mistake would come and go and push the lines below down and back, so it
// waits until the caret leaves the box for another place in the editor. Another program taking the focus changes nothing.
void PresetEditPane::NoteCaretBox(UINT code, HWND control) {
	if (control != m_code.m_hWnd && !LineOfEdit(control)) return;
	HWND caretBox = m_caretBox;
	if (code == EN_SETFOCUS) {
		caretBox = control;
	} else if (control == m_caretBox) {
		const HWND focus = ::GetFocus();
		if (focus && ::GetAncestor(focus, GA_ROOT) == ::GetAncestor(control, GA_ROOT)) caretBox = nullptr;
	}
	if (caretBox == m_caretBox) return;
	m_caretBox = caretBox;
	m_pane.Relayout();
}
