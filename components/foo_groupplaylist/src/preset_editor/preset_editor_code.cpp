#include "stdafx.h"

#include "preset_editor/preset_editor_edit.h"
#include "preset_editor/preset_editor_edit_parts.h"
#include "language/ui_language.h"
#include "controls/ui_spacing.h"
#include "view/cover_line_name.h"

// The Code view of the edit pane: every line of the three parts as an edit box of its pattern, under Header, Cover and
// Labels row, and "Syntax help" under it all. Every row has the same columns, left empty where a row has nothing for
// them: grip, tick, name (a cover text line's in a box), the pattern, ×. The name boxes, which both views show, are here
// too.

using namespace edit_parts;

namespace {

// What a cover text line's name box shows: its name as the panel shows it.
std::string NameBoxText(const PresetLine& line) {
	return CoverLineNameText(ReadCoverLineName(line.name, line.pattern));
}

} // namespace

int PresetEditPane::ComposeCode(Scene& scene, CDCHandle dc, int width, int top) {
	EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	CanvasPane& pane = m_pane;
	const int columnLeft = ColumnLeft();
	const int columnRight = ColumnRight(width);
	const int left = columnLeft + fonts.Px(spacing::kPanelInset);
	const int right = columnRight - fonts.Px(spacing::kPanelInset);

	// A line opened from elsewhere (the preview, a new line) takes the cursor. The sort line opens in the editor under
	// "Sort order", which keeps it.
	const bool sortOpen = state.line < state.lines.size() && state.lines[state.line].kind == PresetLineKind::Sort;
	if (!m_seenOpenLine) {
		m_seenOpenLine = state.line;
	} else if (state.line != m_seenOpenLine && !sortOpen) {
		m_seenOpenLine = state.line;
		m_focusedLine = state.line;
		m_focusOpenLine = true;
	}

	const int rowHeight = fonts.Px(30);
	const int boxHeight = fonts.Px(spacing::kEditBoxHeight);
	const int gap = fonts.Px(6);
	const int gripLeft = left;
	const int tickLeft = gripLeft + fonts.Px(10) + gap;
	const int nameLeft = tickLeft + fonts.Px(spacing::kTickSize) + gap;
	int nameWidth = fonts.Px(spacing::kLineNameWidth);
	for (const char* name : { "One cover per", "Image", "Right end" }) nameWidth = (std::max)(nameWidth, TextWidth(dc, fonts.caption, TrW(name)) + fonts.Px(4)); // ui-text
	const int boxLeft = nameLeft + nameWidth + gap;
	const int removeLeft = right - fonts.Px(spacing::kRemoveButtonWidth);
	const int boxRight = removeLeft - gap;
	// Insert field: a small button inside the right end of the box that has the cursor, a "%" in the grey of the ×.
	const int insertWidth = fonts.Px(22);

	Scene inside;
	int y = top + fonts.Px(6);
	const auto rowOf = [&](size_t index, const std::wstring& name, bool box, bool tick, bool tickOn, int tickAction, const std::wstring& tickTip, COLORREF color) {
		const CRect row(left, y, right, y + rowHeight);
		m_stopTops.push_back(row.top);
		const int boxTop = row.top + (rowHeight - boxHeight) / 2;
		const bool line = index != SIZE_MAX;
		if (line && state.lines[index].kind != PresetLineKind::CoverKey && !IsRightEnd(state.lines[index].kind) && CountOfKind(state.lines, state.lines[index].kind) > 1) {
			const CRect grip(gripLeft, row.top, gripLeft + fonts.Px(10), row.bottom);
			const bool hot = pane.IsHot(kRowGrip, index);
			inside.Draw([=, &fonts, &palette](CDCHandle target) { DrawGrip(target, palette, fonts, grip, hot); });
			inside.Hit(grip, kRowGrip, index);
		}
		if (tick) {
			const CRect square = TickSquare(fonts, tickLeft, row);
			const size_t a = line ? index : 0;
			const bool hot = pane.IsHot(tickAction, a);
			const bool noLine = line && RightEndHasNoLine(state.lines, index);
			inside.Draw([=, &fonts, &palette](CDCHandle target) { DrawTick(target, palette, fonts, square, tickOn, hot, noLine); });
			CRect target = square;
			target.InflateRect(fonts.Px(spacing::kCodeTickHitMargin), fonts.Px(spacing::kCodeTickHitMargin));
			inside.Hit(target, tickAction, a, 0, true, tickTip);
		}
		if (line && state.lines[index].kind == PresetLineKind::CoverText) ComposeNameBox(inside, index, CRect(nameLeft, boxTop, boxLeft - gap, boxTop + boxHeight), color);
		else inside.Draw([=, &fonts, &palette](CDCHandle target) { DrawTextIn(target, fonts.caption, palette.muted, name, CRect(nameLeft, row.top, boxLeft - gap, row.bottom), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS); });
		const std::wstring problem = box && line ? ProblemText(ProblemOfPattern(state.lines[index].pattern)) : std::wstring();
		if (box && line) {
			const bool off = (CanHideLine(state.lines, index) && !state.lines[index].shown) || RightEndHasNoLine(state.lines, index);
			m_lineEditOff[index] = off;
			const bool focused = m_focusedLine == index;
			// A mistake edges the box in red, the cursor in the part's colour.
			const CRect frame(boxLeft, boxTop, boxRight, boxTop + boxHeight);
			const COLORREF edge = !problem.empty() ? palette.danger : focused ? color : off ? palette.border : palette.buttonBorder;
			inside.Draw([=, &fonts, &palette](CDCHandle target) { FillRoundRect(target, frame, fonts.Px(spacing::kSmallRadius), off ? palette.offFill : palette.box, edge, false, !problem.empty() && focused ? fonts.Px(spacing::kFocusBorder) : 1); });
			const int textRight = frame.right - (focused ? insertWidth + fonts.Px(2) : fonts.Px(spacing::kEditTextRight));
			m_lineEditPlaces[index] = CRect(frame.left + fonts.Px(spacing::kEditTextLeft), frame.top + (boxHeight - fonts.lineHeight) / 2, textRight, frame.top + (boxHeight + fonts.lineHeight) / 2);
			if (focused) {
				const CRect insert(frame.right - insertWidth, frame.top + fonts.Px(3), frame.right - fonts.Px(3), frame.bottom - fonts.Px(3));
				const bool insertHot = pane.IsHot(kInsertField, index);
				const COLORREF insertFill = pane.IsPressed(kInsertField, index) ? palette.buttonPressed : palette.buttonHot;
				inside.Draw([=, &fonts, &palette](CDCHandle target) {
					if (insertHot) FillRoundRect(target, insert, fonts.Px(spacing::kSmallRadius), insertFill, insertFill);
					DrawTextIn(target, fonts.normal, insertHot ? palette.text : palette.cross, L"%", insert, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
				});
				inside.Hit(insert, kInsertField, index);
			}
			if (CanRemoveLine(state.lines, index)) {
				const CRect remove(removeLeft, boxTop, right, boxTop + boxHeight);
				const bool removeHot = pane.IsHot(kRowRemove, index);
				const bool removePressed = pane.IsPressed(kRowRemove, index);
				inside.Draw([=, &fonts, &palette](CDCHandle target) { DrawRemoveButton(target, palette, fonts, remove, removeHot, removePressed); });
				inside.Hit(remove, kRowRemove, index);
			}
		}
		y = row.bottom;
		if (box && line) {
			const bool typing = index < m_lineEdits.size() && CaretIn(m_lineEdits[index]->m_hWnd);
			if (!problem.empty() && !typing) y = ComposeProblem(inside, dc, palette, fonts, problem, boxLeft, right, y) + fonts.Px(2);
			m_rowPlaces.push_back({ index, CRect(left, row.top, right, y) });
		}
	};

	struct Section {
		EditorPart part;
		PresetLineKind added;
		const char* title;
	};
	const Section sections[] = {
		{ EditorPart::Header, PresetLineKind::Header, "Header" }, // ui-text
		{ EditorPart::Cover, PresetLineKind::CoverText, "Cover" }, // ui-text
		{ EditorPart::Label, PresetLineKind::Label, "Labels row" }, // ui-text
	};
	for (const Section& section : sections) {
		const COLORREF color = PartColor(palette, section.part);
		y += fonts.Px(spacing::kCodeSectionGap);
		const CRect head(left, y, right, y + fonts.Px(28));
		m_stopTops.push_back(head.top);
		const std::wstring title = TrW(section.title);
		const int titleWidth = TextWidth(dc, fonts.bold, title);
		inside.Draw([=, &fonts, &palette](CDCHandle target) {
			target.FillSolidRect(CRect(head.left, head.top + fonts.Px(4), head.left + fonts.Px(spacing::kStripeWidth), head.bottom - fonts.Px(4)), color);
			DrawTextIn(target, fonts.bold, color, title, CRect(head.left + fonts.Px(10), head.top, head.left + fonts.Px(10) + titleWidth, head.bottom), DT_SINGLELINE | DT_VCENTER);
		});
		y = head.bottom + fonts.Px(2);

		if (section.part == EditorPart::Cover) {
			for (size_t index = 0; index < state.lines.size(); ++index) {
				if (state.lines[index].kind == PresetLineKind::CoverKey) rowOf(index, TrW("One cover per"), true, false, false, 0, {}, color);
			}
			rowOf(SIZE_MAX, TrW("Image"), false, true, state.imageShown, kImageShown, ImageTickTip(), color);
		}
		for (size_t index = 0; index < state.lines.size(); ++index) {
			const PresetLine& line = state.lines[index];
			if (PartOfKind(line.kind) != section.part || line.kind == PresetLineKind::CoverKey || IsRightEnd(line.kind)) continue;
			const bool info = line.kind == PresetLineKind::CoverText;
			// A line and its right end stand closer to each other than to the next line.
			if (!info && NumberAmongItsKind(state.lines, index) > 1) y += fonts.Px(spacing::kCodeBlockGap);
			rowOf(index, info ? std::wstring() : Wide(std::to_string(NumberAmongItsKind(state.lines, index))), true, info, line.shown, kRowShown, info ? InfoTickTip() : std::wstring(), color);
			if (const size_t end = RightEndOf(state.lines, index); end != SIZE_MAX) {
				const size_t own = m_rowPlaces.size() - 1;
				rowOf(end, TrW("Right end"), true, true, state.lines[end].shown, kRowShown, RightEndTickTip(RightEndHasNoLine(state.lines, end)), color);
				// The line's row takes its right end in, as in the Visual view: a row dragged by its grip goes below both.
				m_rowPlaces[own].second.bottom = y;
			}
		}

		const int addTop = y + fonts.Px(2);
		const CRect add(boxLeft, addTop, boxRight, addTop + fonts.Px(spacing::kAddRowHeight));
		m_stopTops.push_back(add.top);
		const bool hot = pane.IsHot(kCodeAddLine, static_cast<size_t>(section.added));
		const bool pressed = pane.IsPressed(kCodeAddLine, static_cast<size_t>(section.added));
		inside.Draw([=, &fonts, &palette](CDCHandle target) { DrawAddLineButton(target, palette, fonts, add, color, hot, pressed); });
		inside.Hit(add, kCodeAddLine, static_cast<size_t>(section.added));
		y = add.bottom + fonts.Px(4);
		if (section.part == EditorPart::Label) {
			m_stopTops.push_back(y + fonts.Px(spacing::kCodeBlockGap));
			y = ComposeHideUniform(inside, dc, tickLeft, nameLeft, right, y + fonts.Px(spacing::kCodeBlockGap));
		}
	}
	y += fonts.Px(10);
	scene.Append(inside);

	// Last on the card, at its right: the link to foobar2000's own help on the pattern syntax.
	const int helpWidth = TextWidth(dc, fonts.normal, TrW("Syntax help"));
	m_syntaxLinkPlace = CRect(right - helpWidth, y, right, y + fonts.lineHeight);
	return m_syntaxLinkPlace.bottom + fonts.Px(spacing::kPanelInset);
}

std::optional<size_t> PresetEditPane::LineOfEdit(HWND edit) const {
	for (size_t index = 0; index < m_lineEdits.size(); ++index) {
		if (m_lineEdits[index]->m_hWnd == edit) return index;
	}
	return std::nullopt;
}

// A line's box: the cursor coming in opens that line (and shows it in the preview), typing changes its pattern.
bool PresetEditPane::LineEditCommand(UINT code, HWND control) {
	const std::optional<size_t> line = LineOfEdit(control);
	if (!line) return false;
	EditorState& state = m_host->State();
	if (*line >= state.lines.size()) return true;
	if (code == EN_SETFOCUS) {
		CloseSortEditorForBox();
		m_pane.ScrollToShow(m_lineEditPlaces[*line]);
		if (m_focusedLine == *line && state.line == *line) return true;
		m_focusedLine = *line;
		m_seenOpenLine = *line;
		OpenLine(state, *line);
		m_host->SelectionChanged();
	} else if (code == EN_CHANGE && !m_loading) {
		state.lines[*line].pattern = WindowText(control);
		m_lineEditTexts[*line] = state.lines[*line].pattern;
		m_host->PresetTyped();
	}
	return true;
}

void PresetEditPane::CloseSortEditorForBox() {
	if (m_popup) return;
	const std::optional<size_t> seen = std::exchange(m_seenOpenLine, std::nullopt);
	if (!m_host->CloseSortEditor()) m_seenOpenLine = seen;
}

void PresetEditPane::ComposeNameBox(Scene& scene, size_t index, const CRect& frame, COLORREF partColor) {
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	const std::vector<PresetLine>& lines = m_host->State().lines;
	const bool off = CanHideLine(lines, index) && !lines[index].shown;
	m_lineEditOff[index] = off;
	const COLORREF edge = m_nameFocus == index ? partColor : off ? palette.border : palette.buttonBorder;
	scene.Draw([=, &fonts, &palette](CDCHandle target) { FillRoundRect(target, frame, fonts.Px(spacing::kSmallRadius), off ? palette.offFill : palette.box, edge); });
	m_nameEditPlaces[index] = CRect(frame.left + fonts.Px(spacing::kEditTextLeft), frame.top + (frame.Height() - fonts.lineHeight) / 2, frame.right - fonts.Px(spacing::kEditTextRight), frame.top + (frame.Height() + fonts.lineHeight) / 2);
}

std::optional<size_t> PresetEditPane::LineOfNameEdit(HWND edit) const {
	for (size_t index = 0; index < m_nameEdits.size(); ++index) {
		if (m_nameEdits[index]->m_hWnd == edit) return index;
	}
	return std::nullopt;
}

// A name box: the cursor coming in opens its line; typing names the line as written, unless it reads as the name the line
// already shows, so a name kept as a field's stays one in every UI language. A name typed away to nothing stays empty.
bool PresetEditPane::NameEditCommand(UINT code, HWND control) {
	const std::optional<size_t> line = LineOfNameEdit(control);
	if (!line) return false;
	EditorState& state = m_host->State();
	if (*line >= state.lines.size()) return true;
	if (code == EN_SETFOCUS) {
		CloseSortEditorForBox();
		m_pane.ScrollToShow(m_nameEditPlaces[*line]);
		m_nameFocus = *line;
		if (state.line == *line) {
			m_pane.Relayout();
			return true;
		}
		m_seenOpenLine = *line;
		OpenLine(state, *line);
		m_host->SelectionChanged();
	} else if (code == EN_KILLFOCUS) {
		if (m_nameFocus != *line) return true;
		m_nameFocus.reset();
		m_pane.Relayout();
	} else if (code == EN_CHANGE && !m_loading) {
		const std::string text = WindowText(control);
		m_nameEditTexts[*line] = text;
		if (text == NameBoxText(state.lines[*line])) return true;
		state.lines[*line].name = KeptCoverLineName(text);
		m_host->PresetTyped();
	}
	return true;
}

// A pattern box and a name box per line, made as lines come. The name box is made first, so Tab goes from a line's name to
// its pattern.
void PresetEditPane::PlaceLineEdits() {
	const EditorState& state = m_host->State();
	const UiFonts& fonts = m_host->Fonts();
	const bool more = m_lineEdits.size() < state.lines.size();
	while (m_lineEdits.size() < state.lines.size()) {
		CRect none;
		CEdit box;
		box.Create(m_pane, none, nullptr, WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL, 0, kFirstNameEditId + static_cast<int>(m_nameEdits.size()));
		auto name = std::make_unique<HintEdit>();
		name->Attach(box, m_host->Palette());
		name->SetFont(fonts.normal);
		name->SetCueBannerText(TrW("Name").c_str());
		m_host->DarkHooks().AddEditBox(*name);
		m_nameEdits.push_back(std::move(name));
		m_nameEditTexts.emplace_back();
		m_nameEditOffPlaced.push_back(false);
		auto edit = std::make_unique<CEdit>();
		edit->Create(m_pane, none, nullptr, WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL, 0, kFirstLineEditId + static_cast<int>(m_lineEdits.size()));
		edit->SetFont(fonts.code);
		m_host->DarkHooks().AddEditBox(*edit);
		m_lineEdits.push_back(std::move(edit));
		m_lineEditTexts.emplace_back();
		m_lineEditOffPlaced.push_back(false);
	}
	// A new window goes last among its siblings, and the Tab order is theirs: the link goes back after the new boxes.
	if (more) m_syntaxLink.SetWindowPos(HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
	m_pane.PlaceChild(m_syntaxLink, m_syntaxLinkPlace, !m_syntaxLinkPlace.IsRectEmpty());
	for (size_t index = 0; index < m_lineEdits.size(); ++index) {
		CEdit& edit = *m_lineEdits[index];
		const bool exists = index < state.lines.size();
		const bool shown = m_codeView && exists && index < m_lineEditPlaces.size() && !m_lineEditPlaces[index].IsRectEmpty();
		if (exists && m_lineEditTexts[index] != state.lines[index].pattern) {
			pfc::vartoggle_t<bool> loading(m_loading, true);
			uSetWindowText(edit, state.lines[index].pattern.c_str());
			m_lineEditTexts[index] = state.lines[index].pattern;
		}
		m_pane.PlaceChild(edit, shown ? m_lineEditPlaces[index] : CRect(), shown);
		const bool off = exists && index < m_lineEditOff.size() && m_lineEditOff[index];
		if (off != m_lineEditOffPlaced[index]) {
			m_lineEditOffPlaced[index] = off;
			edit.Invalidate();
		}

		HintEdit& name = *m_nameEdits[index];
		const bool named = exists && state.lines[index].kind == PresetLineKind::CoverText;
		const bool nameShown = named && index < m_nameEditPlaces.size() && !m_nameEditPlaces[index].IsRectEmpty();
		if (named) {
			const std::string text = NameBoxText(state.lines[index]);
			if (m_nameEditTexts[index] != text) {
				pfc::vartoggle_t<bool> loading(m_loading, true);
				uSetWindowText(name, text.c_str());
				m_nameEditTexts[index] = text;
			}
		}
		m_pane.PlaceChild(name, nameShown ? m_nameEditPlaces[index] : CRect(), nameShown);
		if (off != m_nameEditOffPlaced[index]) {
			m_nameEditOffPlaced[index] = off;
			name.Invalidate();
		}
	}
	if (m_focusOpenLine) {
		m_focusOpenLine = false;
		if (m_codeView && state.line < state.lines.size() && state.line < m_lineEdits.size() && state.line < m_lineEditPlaces.size() &&
		    !m_lineEditPlaces[state.line].IsRectEmpty()) {
			CEdit& edit = *m_lineEdits[state.line];
			edit.SetFocus();
			edit.SetSel(edit.GetWindowTextLength(), edit.GetWindowTextLength());
		}
	}
}
