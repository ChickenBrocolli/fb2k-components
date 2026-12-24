#include "stdafx.h"

#include "preset_editor/preset_editor_edit.h"
#include "preset_editor/preset_editor_edit_parts.h"
#include "preset_editor/pattern_tools.h"
#include "language/ui_language.h"
#include "controls/ui_spacing.h"

// The edit pane's mouse: presses, drags of rows, and what each button and row does (Act). Presses and drags of chips and
// of the field buttons are the chip editor's.

using namespace edit_parts;

void PresetEditPane::AimRowDrop() {
	if (!m_rowDragging || !m_pressedRow) return;
	const std::optional<CPoint> at = m_pane.ContentAt(m_rowAt);
	std::vector<std::pair<size_t, ChipRect>> rows;
	for (const auto& [index, place] : m_rowPlaces) rows.push_back({ index, RectOf(place) });
	const int half = m_host->Fonts().Px(spacing::kRowHeight) / 2;
	const std::optional<size_t> drop = at ? RowDropAt(rows, m_host->State().lines, *m_pressedRow, at->x, at->y, half) : std::nullopt;
	if (drop == m_rowDrop) return;
	m_rowDrop = drop;
	m_pane.Relayout();
}

void PresetEditPane::CancelRowDrag() {
	if (!m_pressedRow) return;
	m_pressedRow.reset();
	m_rowDragging = false;
	m_rowDrop.reset();
	m_pane.Relayout();
}

void PresetEditPane::CanvasMouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint point, const SceneHit* hit) {
	if (&pane == &m_stylePane || &pane == &m_parts) {
		if (event == CanvasPane::Mouse::Up && hit && pane.IsClick()) Act(*hit);
		return;
	}
	if (&pane == &m_palette) {
		m_chips.Mouse(pane, event, point, hit);
		return;
	}
	const EditorState& state = m_host->State();
	switch (event) {
	case CanvasPane::Mouse::Down: {
		m_pressedRow.reset();
		m_rowDragging = false;
		m_rowDrop.reset();
		m_pressPoint = point;
		// The press that closed a popup on the button that opens it leaves it closed.
		const bool closedStyle = std::exchange(m_closedStyle, false) && m_closedTime == GetMessageTime();
		m_skipStyle = hit && hit->action == kLineStyle && closedStyle;
		// Empty space: no button or row under it, and not in the open line's box of chips. A press that closed a chip's
		// popup only closes that.
		m_emptyPress = !hit && !m_codeView && !m_popup && !m_chips.PickedBox().PtInRect(point) && !closedStyle && !m_chips.ClosedByThisPress()
			&& std::none_of(m_rowPlaces.begin(), m_rowPlaces.end(), [&](const auto& row) { return row.first == RowOfLine(state.lines, state.line) && row.second.PtInRect(point); });
		if (hit && hit->action == kRowGrip) m_pressedRow = hit->a;
		m_chips.Mouse(pane, event, point, hit);
		return;
	}
	case CanvasPane::Mouse::Move:
		if (m_chips.Mouse(pane, event, point, hit) || !m_pressedRow) return;
		if (!m_rowDragging && std::abs(point.x - m_pressPoint.x) < GetSystemMetrics(SM_CXDRAG) && std::abs(point.y - m_pressPoint.y) < GetSystemMetrics(SM_CYDRAG)) return;
		m_rowDragging = true;
		m_rowAt = CPoint(point.x, point.y - pane.ScrollTop());
		pane.ClientToScreen(&m_rowAt);
		AimRowDrop();
		return;
	case CanvasPane::Mouse::Up: {
		const bool emptyPress = std::exchange(m_emptyPress, false);
		const std::optional<size_t> pressedRow = std::exchange(m_pressedRow, std::nullopt);
		const bool rowDragging = std::exchange(m_rowDragging, false);
		const std::optional<size_t> rowDrop = std::exchange(m_rowDrop, std::nullopt);
		if (rowDragging && pressedRow) {
			pane.Relayout();
			if (rowDrop) MoveLine(*pressedRow, *rowDrop);
			return;
		}
		if (m_chips.Mouse(pane, event, point, hit)) return;
		if (!hit) {
			if (emptyPress && !m_chips.PickedBox().PtInRect(point)) CloseOpenLine();
			return;
		}
		if (pane.IsClick() && hit->action != kRowGrip) Act(*hit);
		return;
	}
	case CanvasPane::Mouse::Double:
		m_chips.Mouse(pane, event, point, hit);
		return;
	case CanvasPane::Mouse::Cancel:
		m_chips.Mouse(pane, event, point, hit);
		CancelRowDrag();
		return;
	default:
		return;
	}
}

bool PresetEditPane::CloseOpenLine() {
	EditorState& state = m_host->State();
	if (m_codeView || m_popup || (state.line >= state.lines.size() && !state.imageRowPicked)) return false;
	// The open line's edit box is hidden with the line, so the pane takes the focus from it.
	if (const HWND focus = ::GetFocus(); focus && ::IsChild(m_pane, focus)) m_pane.SetFocus();
	state.line = SIZE_MAX;
	state.chip.reset();
	state.imageRowPicked = false;
	m_host->SelectionChanged();
	return true;
}

void PresetEditPane::Act(const SceneHit& hit) {
	EditorState& state = m_host->State();
	const size_t line = hit.a;
	switch (hit.action) {
	case kCard:
		ShowPart(state, static_cast<EditorPart>(hit.a));
		m_host->SelectionChanged();
		return;
	case kRow:
		// A press in the open row keeps the box picked in it.
		if (line != RowOfLine(state.lines, state.line)) {
			OpenLine(state, line);
			m_host->SelectionChanged();
		}
		return;
	case kRuleChip:
		if (state.line == line) ShowPart(state, state.part);
		else OpenLine(state, line);
		m_host->SelectionChanged();
		return;
	case kRowShown:
		if (CanHideLine(state.lines, line) && !RightEndHasNoLine(state.lines, line)) {
			state.lines[line].shown = !state.lines[line].shown;
			m_host->PresetChanged();
		}
		return;
	case kImageShown:
		state.imageShown = !state.imageShown;
		m_host->PresetChanged();
		return;
	case kImageRow:
		if (!state.imageRowPicked) {
			// As in CloseOpenLine.
			if (const HWND focus = ::GetFocus(); focus && ::IsChild(m_pane, focus)) m_pane.SetFocus();
			PickImageRow(state);
			m_host->SelectionChanged();
		}
		return;
	case kRowRemove:
		if (CanRemoveLine(state.lines, line)) {
			const PresetLineKind kind = state.lines[line].kind;
			const size_t span = LinesMovedWith(state.lines, line);
			const bool openRemoved = state.line >= line && state.line < line + span;
			state.lines.erase(state.lines.begin() + static_cast<std::ptrdiff_t>(line), state.lines.begin() + static_cast<std::ptrdiff_t>(line + span));
			state.code.erase(state.code.begin() + static_cast<std::ptrdiff_t>(line), state.code.begin() + static_cast<std::ptrdiff_t>(line + span));
			if (openRemoved) {
				const size_t next = LineOpenAfterRemoving(state.lines, line, kind);
				if (next != SIZE_MAX) OpenLine(state, next);
				else OpenPart(state, PartOfKind(kind));
			} else if (state.line != SIZE_MAX && state.line > line) {
				state.line -= span;
			}
			// In the Code view the cursor goes to the open line's box.
			if (m_codeView) {
				m_seenOpenLine = state.line;
				m_focusedLine = state.line;
				m_focusOpenLine = true;
			}
			m_host->PresetChanged();
		}
		return;
	case kLineLists:
		if (state.line < state.lines.size() && CanListLine(state.lines[state.line])) {
			state.lines[state.line].lists = !state.lines[state.line].lists;
			m_host->PresetChanged();
		}
		return;
	case kLineStyle:
		if (!m_skipStyle) OpenStylePopup();
		return;
	case kStyleSize:
	case kStyleBold:
		if (m_styleLine == RowOfLine(state.lines, state.line) && m_styleLine < state.lines.size() && state.lines[m_styleLine].kind == PresetLineKind::Header) {
			HeaderLineStyle& style = state.lines[m_styleLine].style;
			if (hit.action == kStyleBold) style.bold = !style.bold;
			else if (hit.a < std::size(kStyleSizes)) style.percent = kStyleSizes[hit.a];
			m_host->PresetChanged();
			m_stylePane.Relayout();
			if (hit.action == kStyleSize) ShowLineSize(true);
		}
		return;
	case kLineMode:
		state.code[state.line] = !state.code[state.line];
		state.chip.reset();
		m_host->SelectionChanged();
		if (state.InCode()) m_code.SetFocus();
		return;
	case kCodeAddLine:
		AddLine(static_cast<PresetLineKind>(hit.a));
		return;
	case kInsertField: {
		if (line >= state.lines.size() || line >= m_lineEdits.size()) return;
		const std::optional<std::string> field = ChooseFieldFromList(m_pane, hit.rect, true, true, m_host->Palette(), m_host->Fonts());
		if (!field) return;
		CEdit& edit = *m_lineEdits[line];
		// A box that never had the cursor gets the field at its end.
		const bool hadCursor = m_focusedLine == line;
		edit.SetFocus();
		if (!hadCursor) edit.SetSel(edit.GetWindowTextLength(), edit.GetWindowTextLength());
		edit.ReplaceSel(Wide(*field).c_str(), TRUE);
		return;
	}
	case kAddLine:
		AddLine(state.part == EditorPart::Header ? PresetLineKind::Header : state.part == EditorPart::Cover ? PresetLineKind::CoverText : PresetLineKind::Label);
		return;
	case kHideUniform:
		state.preset.hideUniformLabels = !state.preset.hideUniformLabels;
		m_host->PresetChanged();
		return;
	default:
		return;
	}
}
