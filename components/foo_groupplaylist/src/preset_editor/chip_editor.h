#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <libPPUI/wtl-pp.h>

#include "controls/canvas_pane.h"
#include "controls/drag_ghost.h"
#include "preset_editor/chip_drop.h"
#include "preset_editor/drag_open.h"
#include "text/pattern_chips.h"

// Editing a title formatting pattern as chips: the box of its chips, the edit box in a text chip, the popup under a field
// chip with the text before and after the field, the buttons that put fields and separators in, and the drags of both.
// Used by the preset editor (PresetEditPane) and the Columns page.
//
// The host owns the pane the boxes of chips lie on (the lines pane) and may own another for the buttons. It calls
// ComposeChips and ComposeItems from its ComposeCanvas, passes on the mouse and the commands of those panes, and keeps the
// patterns, by number (lines). One line may be picked: its chips open and the buttons fill it.
class ChipEditor : private CanvasPane::Owner, private CMessageMap {
public:
	class Host {
	public:
		virtual const UiPalette& Palette() = 0;
		virtual const UiFonts& Fonts() = 0;
		// The picked line; SIZE_MAX for none.
		virtual size_t PickedLine() = 0;
		// The selected chip of the picked line.
		virtual std::optional<size_t>& PickedChip() = 0;
		// Whether the picked line is edited as its pattern now: the buttons then put code in it (InsertCode).
		virtual bool PickedInCode() = 0;
		// A line's pattern, which the chip editor changes; null when there is no such line.
		virtual std::string* PatternOf(size_t line) = 0;
		// Whether the field's chip is orange in the line: it differs there from track to track, which splits.
		virtual bool FieldDiffers(size_t /*line*/, const std::string& /*field*/) { return false; }
		// The chips of the picked line changed. typed: a letter was typed.
		virtual void ChipsChanged(bool typed) = 0;
		// Another chip of the picked line is selected, or a chip's popup opened or closed: the panes lay out again.
		virtual void ChipPicked() = 0;
		// Chips were put in a line, or moved to it: it is picked then, with chip its selected chip, and that comes into view.
		virtual void ChipsPutIn(size_t line, std::optional<size_t> chip) = 0;
		// A press on the box of a line that is not picked, on its chip if one is given.
		virtual void PickLine(size_t /*line*/, std::optional<size_t> /*chip*/) {}
		// For a host with closed rows (ChipTarget::closed). What is open now; opens a line a dragged chip rested on, and
		// brings it into view; after a drag that dropped nothing, opens again what was open before.
		virtual OpenSpot OpenNow() { return {}; }
		virtual void OpenForDrag(size_t /*line*/) {}
		virtual void OpenAgain(const OpenSpot& /*before*/) {}
		// Code goes in the picked line's pattern at the cursor.
		virtual void InsertCode(const std::string& code) = 0;
		// The keyboard focus came to the popup under a chip, or left it (PopupHasFocus).
		virtual void PopupFocusMoved() {}

	protected:
		~Host() = default;
	};

	// The actions of the hits it makes, apart from the hosts' own.
	enum Action {
		kFirstAction = 1000,
		// A chip of the picked line (a: the chip), its × and the slot of its text.
		kChip = kFirstAction,
		kChipRemove,
		kChipSlot,
		// The box of a line that is not picked (a: the line), or a chip in it (b: the chip, from 1).
		kPickBox,
		// A button (a: its number among the items of the last ComposeItems).
		kItem,
	};

	struct Options {
		// A press on a field chip opens the popup for the text around it. A sort order is fields alone.
		bool textPopup = true;
		// "More fields..." lists the values of the whole group as well (group_values.h).
		bool groupValues = false;
		// Its edit boxes take Enter and Esc themselves (EndChipText, ClosePopup), for a window whose dialog would close by
		// them, and Tab goes out of the popup to what is beside the lines pane. Without it the window calls those.
		bool ownsKeys = false;
	};

	// lines: the pane the boxes lie on. Known from the start, as a pane lays out while its window is made.
	ChipEditor(CanvasPane& lines, Host& host) : m_lines(lines), m_host(host) {}
	// After the window of lines. parent: the window the popup lies on.
	void Create(HWND parent, const Options& options);
	void PaletteChanged();

	// How a box of chips lies on the lines pane. ComposeChips is called for each after BeginLayout.
	struct ChipBox {
		size_t line = 0;
		int left = 0;
		int top = 0;
		int right = 0;
		// The box is as tall as its chips, and at least this.
		int minHeight = 0;
		// Kept free of chips at the right, inside the box, such as for the pane's scroll bar.
		int rightInset = 0;
		// Picked: its chips are selected, opened and taken away. Other: a press picks the line. Fixed: the pattern only shows.
		enum class Use { Picked, Other, Fixed } use = Use::Picked;
		// Chips against the right edge.
		bool toEnd = false;
		bool takesBar = true;
		// The box's edge; edgeWidth 0: the host draws the edge.
		COLORREF edge = 0;
		int edgeWidth = 1;
		// Said dimly in the box while it has no chips.
		std::wstring emptyHint;
		// The chips are paled: what the box holds does not show now. They are put in, moved and taken away as ever.
		bool off = false;
	};
	// Forgets the places of the last layout.
	void BeginLayout();
	// Gives back the bottom of the box.
	int ComposeChips(Scene& scene, CDCHandle dc, const ChipBox& box);
	// Another place on the lines pane that takes a dropped chip, such as a closed row.
	void AddTarget(ChipTarget target) { m_targets.push_back(std::move(target)); }
	// Whether a chip dragged now would go in the line.
	bool DropsOn(size_t line) const { return m_drop && m_drop->line == line; }
	// The line where it would go, at x, over a chip that goes from top to bottom.
	void DrawChipDrop(Scene& scene, int x, int top, int bottom) const;
	// The box of the picked line's chips from the last layout, and where a chip of it is; empty when there is none.
	const CRect& PickedBox() const { return m_pickedBox; }
	CRect PickedPlace(size_t chip) const { return chip < m_pickedPlaces.size() ? m_pickedPlaces[chip] : CRect(); }

	// A button: a field, a text or separator, "More fields..." or "Type text".
	struct Item {
		enum class Kind { Field, Text, MoreFields, TypeText };
		Kind kind = Kind::Field;
		std::string text;
		bool enabled = true;
		// Drawn as a field that differs per track.
		bool differs = false;
	};
	struct ItemRow {
		std::wstring name;
		std::vector<Item> items;
	};
	struct ItemLayout {
		int left = 0;
		int top = 0;
		int right = 0;
		int labelWidth = 0;
		int rowHeight = 0;
		int gap = 0;
		// Items that do not fit go on in a row below; otherwise they are left out from the end, but the last, a button, stays.
		bool wraps = true;
		// The colour behind the buttons.
		COLORREF ground = 0;
	};
	// The rows of buttons on pane, each with its name before it. Gives back where a row after them would start.
	int ComposeItems(Scene& scene, CDCHandle dc, CanvasPane& pane, const ItemLayout& layout, const std::vector<ItemRow>& rows);

	// From the host's CanvasMouse, for the lines pane and the buttons' pane. True when it took the event: a drag of a chip or
	// a button goes on or ends, or the release was on one. It never takes a Down, but may lay the panes out again then, after
	// which hit is no longer valid: the host does its own part first.
	bool Mouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint point, const SceneHit* hit);
	// From the host's CanvasPlaced for the lines pane, in this order; the host may scroll in between.
	void LoadText();
	void Placed();
	// From the host's CanvasTimer for the lines pane, for a host with closed rows.
	void Timer(UINT_PTR timer);
	// From the host's CanvasCommand for the lines pane. True when the control is the box in a text chip.
	bool Command(UINT code, HWND control);

	// The box in a text chip, when it has the cursor, gives it up: apply keeps what was typed (Enter, a press outside),
	// otherwise the chip's text comes back (Esc). False when the box did not have the cursor.
	bool EndChipText(bool apply);
	// Whether the box holds text its chip does not have yet: it goes in when the box loses the cursor.
	bool TextPending() const { return PendingText().has_value(); }
	// Whether point, on the screen, is on the box in a text chip.
	bool ChipTextHasPoint(CPoint screen) const;

	bool PopupOpen() const { return m_popup.m_hWnd && m_popup.IsWindowVisible(); }
	bool PopupHasFocus() const { return m_popup.m_hWnd && m_popup.HasFocus(); }
	HWND PopupWindow() const { return m_popup.m_hWnd; }
	void RelayoutPopup() {
		if (PopupOpen()) m_popup.Relayout();
	}
	// What is typed in the popup shows at once; apply false (Esc) brings back the chip as it was when the popup opened.
	void ClosePopup(bool apply);
	// Whether a press being handled closed the popup.
	bool ClosedByThisPress() const { return m_closedChip && m_closedTime == GetMessageTime(); }

	// For the dark mode hooks. Null for those it was made without.
	std::vector<HWND> EditBoxes() const { return { m_text.m_hWnd, m_before.m_hWnd, m_after.m_hWnd }; }
	// The colours of an edit box on the box colour.
	HBRUSH EditColors(HDC dc);

private:
	// The popup's boxes, for their keys (CEditPPHooks). The popup lies over the page, so it is first among its windows, and
	// Tab from it would go to the first control of the page rather than on from the chip.
	static constexpr DWORD kPopupBoxes = 1;
	BEGIN_MSG_MAP_EX(ChipEditor)
	ALT_MSG_MAP(kPopupBoxes)
		MSG_WM_GETDLGCODE(OnPopupDlgCode)
		MSG_WM_KEYDOWN(OnPopupKey)
	END_MSG_MAP()

private:
	UINT OnPopupDlgCode(LPMSG message);
	void OnPopupKey(UINT key, UINT, UINT);
	// Tab in the last box, or Shift+Tab in the first.
	bool LeavesPopup(UINT key) const;

	int ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) override;
	void CanvasMouse(CanvasPane&, CanvasPane::Mouse, CPoint, const SceneHit*) override {}
	COLORREF CanvasBackground(CanvasPane&) override { return m_host.Palette().box; }
	COLORREF CanvasThumbColor(CanvasPane&) override { return m_host.Palette().faint; }
	void CanvasPlaced(CanvasPane& pane) override;
	void CanvasCommand(CanvasPane& pane, UINT code, int id, HWND control) override;
	void CanvasFocusMoved(CanvasPane&) override { m_host.PopupFocusMoved(); }
	HBRUSH CanvasChildColors(CanvasPane&, HDC dc, HWND) override { return EditColors(dc); }

	std::vector<PatternChip> PickedChips() const;
	void SetChips(std::vector<PatternChip> chips, std::optional<size_t> selected, bool typed = false);
	// Puts chips in the picked line after the selected chip, or at its end; with none picked they have nowhere to go.
	void InsertChips(std::vector<PatternChip> chips);
	// The selected text chip's box takes the cursor, its text selected or the caret at one end.
	enum class Caret { All, Start, End };
	void FocusText(Caret caret = Caret::All);
	std::optional<std::string> PendingText() const;
	void CommitText();

	void Press(CanvasPane& pane, CPoint point, const SceneHit* hit);
	bool Move(CanvasPane& pane, CPoint point);
	bool Release(CanvasPane& pane, const SceneHit* hit);
	bool Cancel();
	void Act(CanvasPane& pane, const SceneHit& hit);
	void PressItem(CanvasPane& pane, const Item& item, const CRect& place);
	// The chip is dragged to point, on pane's content: its picture and m_drop follow. from: the line it was dragged out of,
	// nothing for a button.
	void DragTo(CanvasPane& pane, CPoint point, const PatternChip& chip, std::optional<size_t> from);
	// m_drop for the boxes now under the dragged chip, and the lines pane shows it: after the pointer moved, or the boxes
	// under it by a scroll.
	void AimDrop();
	// The timer goes while a closed row under the dragged chip waits to open.
	static constexpr UINT_PTR kOpenTimer = 1;
	void SetOpenTimer();
	// The drag is over: no picture, nothing to aim, and no row waits to open. Gives back what was open before rows opened
	// by themselves, for PutBack.
	std::optional<OpenSpot> EndDrag();
	// Nothing was dropped: the lines show as before the drag.
	void PutBack(const std::optional<OpenSpot>& before);
	// The picture of a dragged chip that follows the pointer, from the chip's place and the pointer, both on pane's content;
	// the chip's own place is drawn faded until the drop.
	void StartGhost(CanvasPane& pane, const CRect& chip, CPoint point, const std::function<void(CDCHandle, const CRect&)>& draw);
	// Where the last layout put a chip.
	CRect ChipPlace(const ChipSpot& chip) const;

	void OpenPopup(size_t chip);
	void ApplyPopup();
	// Under its chip, its left edge with the chip's, within the parent.
	void PlaceUnderChip();

	CanvasPane& m_lines;
	Host& m_host;
	Options m_options;
	bool m_loading = false;
	CBrush m_editBrush;
	COLORREF m_editBrushColor = CLR_INVALID;
	// The keys of the boxes, with Options::ownsKeys.
	std::vector<std::unique_ptr<CEditPPHooks>> m_keys;

	// The text of the selected text chip, which sits in the chip, and where it goes on the content; empty when hidden.
	CEdit m_text;
	CRect m_textPlace;
	// The line and text chip whose text the box holds; m_textFor adds that chip's text, so the box takes it again when
	// another chip comes to the same place (LoadText).
	size_t m_textLine = SIZE_MAX;
	size_t m_textChip = SIZE_MAX;
	std::string m_textFor;

	// The popup under a field chip.
	CanvasPane m_popup;
	CEdit m_before;
	CEdit m_after;
	CRect m_beforePlace, m_afterPlace;
	// The line and chip the popup edits, and the line's pattern when it opened, which Esc brings back.
	size_t m_popupLine = SIZE_MAX;
	size_t m_popupChip = SIZE_MAX;
	std::string m_popupPattern;
	// The chip whose popup a press on the window just closed: the release on the same chip does not open it again.
	std::optional<size_t> m_closedChip;
	LONG m_closedTime = 0;
	bool m_skipOpen = false;

	// The boxes and other targets of the last layout, and where among them the dragged chip goes when it is let go now;
	// nothing off them.
	std::vector<ChipTarget> m_targets;
	std::optional<ChipDrop> m_drop;
	CRect m_pickedBox;
	std::vector<CRect> m_pickedPlaces;
	std::vector<Item> m_items;

	// What the press began on: a chip of a box, or a button, its number and what it is, on which pane.
	std::optional<ChipSpot> m_pressedChip;
	struct PressedItem {
		size_t index = 0;
		Item item;
		CanvasPane* pane = nullptr;
		CRect place;
	};
	std::optional<PressedItem> m_pressedItem;
	CPoint m_pressPoint;
	bool m_dragging = false;
	// The chip being dragged, the line it was dragged out of (nothing for a button), and the pointer on the screen.
	struct Dragged {
		PatternChip chip;
		std::optional<size_t> from;
		CPoint at;
	};
	std::optional<Dragged> m_dragged;
	// The closed rows that open under the chip, and where the pointer was on the screen when the last one did.
	DragOpen m_dragOpen;
	CPoint m_openedAt;
	// The dragged chip's picture, and where the pointer is on it.
	DragGhost m_ghost;
	CPoint m_ghostOffset;
};
