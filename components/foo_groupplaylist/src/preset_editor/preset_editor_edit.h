#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "controls/canvas_pane.h"
#include "controls/hint_edit.h"
#include "controls/link_button.h"
#include "preset_editor/chip_editor.h"
#include "preset_editor/preset_editor_internal.h"
#include "text/pattern_chips.h"

// The right side of the preset editor: one card, in one of two views its tabs pick. Both show the same lines.
// - Visual (preset_editor_edit.cpp): the section picker (Header, Cover, Labels row), the picked part's lines with one open,
//   built from chips (ChipEditor), and the field buttons that fill it (preset_editor_palette.cpp). Each has a window of its
//   own, so only the lines scroll.
// - Code (preset_editor_code.cpp): every line of the three parts as an edit box of its pattern.
// Made as a popup, the pane is the small editor under "Sort order" (SortBar): the open line's boxes and the field buttons,
// hidden until shown, as tall as what it holds.
class PresetEditPane : private CanvasPane::Owner, private ChipEditor::Host {
public:
	void Create(HWND parent, EditorHost* host, bool popup = false);
	void Relayout();
	// Where the pane goes on its parent: inside the card's top and bottom edges, from the preview to the window's edge.
	void Place(const CRect& place);
	// The card on the parent, which the parent draws with its top and bottom edges; empty before Place.
	CRect CardRect() const;
	HWND Window() const { return m_pane.m_hWnd; }
	// Every window the pane made, for the dark mode hooks.
	std::vector<HWND> Windows() const { return { m_pane.m_hWnd, m_parts.m_hWnd, m_palette.m_hWnd, m_chips.PopupWindow(), m_stylePane.m_hWnd }; }
	bool CodeView() const { return m_codeView; }
	void PaletteChanged();
	void SetCodeView(bool code);
	// The popup of the open line: the text before and after a field chip (ChipEditor), or a header line's size and bold.
	// One is open at a time.
	bool ChipPopupOpen() const { return m_chips.PopupOpen() || StylePopupOpen(); }
	HWND ChipPopupWindow() const { return StylePopupOpen() ? m_stylePane.m_hWnd : m_chips.PopupWindow(); }
	// apply false (Esc) brings back the chip as it was when its popup opened. A size or bold stays either way.
	void CloseChipPopup(bool apply);
	bool EndChipText(bool apply) { return m_chips.EndChipText(apply); }
	bool ChipTextHasPoint(CPoint screen) const { return m_chips.ChipTextHasPoint(screen); }
	// In the Visual view, leaves no line open (a press on empty space, Esc). False when no line was open or the view
	// is Code.
	bool CloseOpenLine();
	// The edit boxes made with the pane, for the dark mode hooks. Those made later, a line's boxes, go to
	// EditorHost::DarkHooks one by one (PlaceLineEdits).
	std::vector<HWND> EditBoxes() const {
		std::vector<HWND> boxes = m_chips.EditBoxes();
		boxes.insert(boxes.end(), { m_code.m_hWnd, m_sizeBox.m_hWnd });
		std::erase(boxes, nullptr);
		return boxes;
	}

private:
	int ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) override;
	void CanvasMouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint point, const SceneHit* hit) override;
	COLORREF CanvasBackground(CanvasPane& pane) override;
	COLORREF CanvasThumbColor(CanvasPane& pane) override;
	void CanvasPlaced(CanvasPane& pane) override;
	void CanvasCommand(CanvasPane& pane, UINT code, int id, HWND control) override;
	HBRUSH CanvasChildColors(CanvasPane& pane, HDC dc, HWND child) override;
	void CanvasOverlay(CanvasPane& pane, CDCHandle dc) override;
	CRect CanvasHidden(CanvasPane& pane) override;
	bool CanvasShape(CanvasPane& pane, CRgn& inside) override;
	void CanvasTimer(CanvasPane&, UINT_PTR timer) override { m_chips.Timer(timer); }
	int CanvasSnap(CanvasPane& pane, int top, int direction) override;

	// The chip editor's lines are the preset's.
	const UiPalette& Palette() override { return m_host->Palette(); }
	const UiFonts& Fonts() override { return m_host->Fonts(); }
	size_t PickedLine() override { return m_host->State().line; }
	std::optional<size_t>& PickedChip() override { return m_host->State().chip; }
	bool PickedInCode() override { return m_host->State().InCode(); }
	std::string* PatternOf(size_t line) override;
	bool FieldDiffers(size_t line, const std::string& field) override;
	void ChipsChanged(bool typed) override;
	void ChipPicked() override { m_host->SelectionChanged(); }
	void ChipsPutIn(size_t line, std::optional<size_t> chip) override;
	void PickLine(size_t line, std::optional<size_t> chip) override;
	OpenSpot OpenNow() override;
	void OpenForDrag(size_t line) override;
	void OpenAgain(const OpenSpot& before) override;
	// Opens the line a chip is dropped on or rests on; the next layout brings it into view (ShowSelection).
	void OpenForChip(size_t line);
	void InsertCode(const std::string& code) override;
	// The edit column on a pane that runs from the preview to the window's edge: kPaneGap from the preview's scroll bar,
	// kWindowMargin from the edge.
	int ColumnLeft() const;
	int ColumnRight(int width) const;
	// The card in the client coordinates of one of the pane's windows on it.
	CRect CardOn(const CanvasPane& pane) const;

	// The section picker: the three parts side by side, each with its colour bar, its name and what it holds.
	int ComposeParts(Scene& scene, CDCHandle dc, int width);
	int PartsHeight() const;

	// Visual (preset_editor_edit.cpp, preset_editor_edit_boxes.cpp, preset_editor_edit_mouse.cpp,
	// preset_editor_edit_changes.cpp).
	int ComposeVisual(Scene& scene, CDCHandle dc, int width, int top);
	int ComposeRow(Scene& inside, Scene& rows, CDCHandle dc, size_t index, int left, int right, int top);
	int ComposeRule(Scene& inside, Scene& rows, CDCHandle dc, int left, int right, int top, size_t line, const std::wstring& before,
	                COLORREF color, const std::wstring& tip);
	int ComposePopup(Scene& scene, CDCHandle dc, int width);
	// The open row's boxes for line (and its right end). beside: what stands right of them in the row (its ×), or empty.
	int ComposeOpenLine(Scene& scene, CDCHandle dc, int left, int top, int right, size_t line, const CRect& beside);
	int ComposeBox(Scene& scene, CDCHandle dc, int left, int top, int right, size_t line, bool edged);
	int ComposeChips(Scene& scene, CDCHandle dc, int left, int top, int right, size_t line, bool edged);
	int OneRowBoxHeight() const;
	// "Hide a label that is the same for the whole group", under the labels in either view.
	int ComposeHideUniform(Scene& scene, CDCHandle dc, int left, int textLeft, int right, int top);
	void Act(const SceneHit& hit);
	// m_rowDrop for the rows now under the row dragged by its grip, and the lines show it: after the pointer moved, or the
	// lines under it by a scroll.
	void AimRowDrop();
	// The place on the content of a row or button that the bottom edge would cut; it is kept out of view (CanvasHidden), so
	// the list never ends in half a row. Empty when nothing is cut.
	CRect HiddenPart() const;
	void LoadEdits();
	void ShowSelection();
	// Moves a line, with its right end, to before the line at before (both of its kind; the end of its kind when before
	// is past them).
	void MoveLine(size_t from, size_t before);
	// Adds a line of the kind after the last of its kind (a label line with its right end), and opens it.
	void AddLine(PresetLineKind kind);
	void DrawRowDrop(Scene& scene, int left, int right);
	// A press ended without its release (the mouse went to another window): the row goes back, nothing moves.
	void CancelRowDrag();

	// The field buttons and the popup of a header line's size and bold (preset_editor_palette.cpp).
	int ComposePalette(Scene& scene, CDCHandle dc, int left, int top, int right);
	int ComposeDock(Scene& scene, CDCHandle dc, int width);
	// Places the pane's windows on the card. Visual: the section picker on top, the field buttons at the bottom as tall as
	// they are (at most two thirds of what the picker leaves, then they scroll), the lines between. Code: the lines alone.
	void PlaceDock();
	// The open header line's size and bold, in a popup under the Aa button. A choice shows at once and stays when the popup
	// closes, by Esc as well.
	int ComposeStylePopup(Scene& scene, CDCHandle dc, int width);
	int StylePopupWidth(CDCHandle dc) const;
	int SizeBoxWidth(CDCHandle dc) const;
	bool StylePopupOpen() const { return m_stylePane.m_hWnd && m_stylePane.IsWindowVisible(); }
	void OpenStylePopup();
	void CloseStylePopup();
	void PlaceStylePopup();
	// The size box shows the popup line's size, but not over a number being typed in it unless force (a size button was
	// pressed, the box was left).
	void ShowLineSize(bool force);
	// A number typed in the size box sizes the line once it is a size a line takes; leaving the box takes the nearest one.
	void TakeTypedSize(bool leaving);

	// Code (preset_editor_code.cpp).
	int ComposeCode(Scene& scene, CDCHandle dc, int width, int top);
	void PlaceLineEdits();
	std::optional<size_t> LineOfEdit(HWND edit) const;
	bool LineEditCommand(UINT code, HWND control);
	// A box taking the cursor closes the editor under "Sort order" first. The line that opens again then does not take the
	// cursor from the box.
	void CloseSortEditorForBox();
	// A cover text line's name box (either view): its frame, greyed while the line is hidden, and the edit box in it.
	void ComposeNameBox(Scene& scene, size_t index, const CRect& frame, COLORREF partColor);
	std::optional<size_t> LineOfNameEdit(HWND edit) const;
	bool NameEditCommand(UINT code, HWND control);
	// Keeps m_caretBox: a pattern box's mistake is told in red below it only while the caret is not in it.
	void NoteCaretBox(UINT code, HWND control);
	bool CaretIn(HWND box) const { return m_caretBox && m_caretBox == box; }

	EditorHost* m_host = nullptr;
	CanvasPane m_pane;
	// The section picker above the lines and the field buttons docked under them (the Visual view of the right pane only).
	CanvasPane m_parts;
	CanvasPane m_palette;
	CRect m_place;
	bool m_popup = false;
	ChipEditor m_chips{ m_pane, *this };
	// The open line's pattern (its code), and where its box goes on the content, from the last layout; empty when it is not
	// shown.
	CEdit m_code;
	CRect m_codePlace;
	// The pattern box (the open line's code box, or a line's box in the Code view) the caret is in.
	HWND m_caretBox = nullptr;
	// The text the open line's code box holds. The box takes the line's pattern only when it differs from this (LoadEdits),
	// and what is typed goes to both, so a new layout never writes over what is being typed.
	std::string m_codeText;
	bool m_loading = false;
	CBrush m_offBrush;
	COLORREF m_offBrushColor = CLR_INVALID;

	// The popup with the size and bold of the header line m_styleLine (OpenStylePopup), opened from the Aa button at
	// m_styleButtonPlace on the content.
	CanvasPane m_stylePane;
	size_t m_styleLine = SIZE_MAX;
	CRect m_styleButtonPlace;
	// A press on the window just closed it (at m_closedTime): on that button it stays closed.
	bool m_closedStyle = false;
	LONG m_closedTime = 0;
	bool m_skipStyle = false;
	// The "A" of each size choice, small to large.
	CFont m_sizeMarks[3];
	// The size in percent, beside the choices.
	CEdit m_sizeBox;
	CRect m_sizePlace;
	// The press was on empty space of the Visual view, and closed no popup: its release there closes the open line.
	bool m_emptyPress = false;

	// The rows and buttons from the last layout, on the content: their tops are where a scroll stops, and in the Visual view
	// their bottoms are where the view may end without cutting one, and m_partBox is the box to cover a cut row in.
	std::vector<int> m_stopTops;
	std::vector<int> m_stopBottoms;
	CRect m_partBox;
	// The Cover part's Image row from the last layout, on the content; empty when another part is picked.
	CRect m_imageRowPlace;
	CPoint m_pressPoint;

	// The rows of lines where the last layout put them (either view), for a drag by a row's grip.
	std::vector<std::pair<size_t, CRect>> m_rowPlaces;
	std::optional<size_t> m_pressedRow;
	bool m_rowDragging = false;
	// The pointer on the screen, and the line the row goes before when it is let go now (RowDropAt); nothing off the rows of
	// its kind.
	CPoint m_rowAt;
	std::optional<size_t> m_rowDrop;

	// The Code view: an edit box per line, where each goes, and the text each holds.
	bool m_codeView = false;
	std::vector<std::unique_ptr<CEdit>> m_lineEdits;
	std::vector<CRect> m_lineEditPlaces;
	std::vector<std::string> m_lineEditTexts;
	// Lines whose boxes are greyed: an unticked cover text line or right end, and a right end that has no line to show beside.
	std::vector<bool> m_lineEditOff;
	// The greying each box was last drawn with, to repaint a box when it changes.
	std::vector<bool> m_lineEditOffPlaced;
	// The name boxes, in both views: one per line, where each goes (only a cover text line's is placed), the text each holds,
	// its greying (m_lineEditOff) as last drawn, and the line whose name box has the cursor.
	std::vector<std::unique_ptr<HintEdit>> m_nameEdits;
	std::vector<CRect> m_nameEditPlaces;
	std::vector<std::string> m_nameEditTexts;
	std::vector<bool> m_nameEditOffPlaced;
	std::optional<size_t> m_nameFocus;
	// "Syntax help" under the Code view's lines (foobar2000's own help), and where it goes on the content; empty in the
	// Visual view.
	SyntaxLink m_syntaxLink;
	CRect m_syntaxLinkPlace;
	// The line whose box has or last had the cursor; only its row shows Insert field.
	std::optional<size_t> m_focusedLine;
	// The open line the Code view last saw (SIZE_MAX: none was open): when another line opens (from the preview, a new
	// line), its box takes the cursor. Nothing: the next open line is taken as seen, and the cursor stays where it is.
	std::optional<size_t> m_seenOpenLine;
	bool m_focusOpenLine = false;
};
