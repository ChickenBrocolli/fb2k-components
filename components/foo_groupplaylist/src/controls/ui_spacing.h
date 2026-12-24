#pragma once

// The spacing of the windows the component draws itself (the preset editor and its popups), in pixels at 96 DPI, for
// UiFonts::Px. Named here: values that mean the same in several places. A number used for one thing in one place stays
// where it is. Where two places use different numbers for the same idea, each has its own name; they are not merged.
namespace spacing {

// Corners.
constexpr int kPanelRadius = 5; // the large boxes: the part box, the cards, the field buttons' box, the preview
constexpr int kRadius = 4; // buttons, chips, the boxes of chips and of a pattern, lists
constexpr int kSmallRadius = 3; // ticks, small fills, the Code view's pattern boxes, the chip popup's boxes

// Lines.
constexpr int kFocusBorder = 2; // the edge of an open, selected or focused box
constexpr int kStripeWidth = 3; // the bar in a part's colour: at the left of an open row or a section, on top of a card

// The window and its panes.
constexpr int kWindowMargin = 24; // the window's left and right edges: top bar, the panes, footer
constexpr int kPageInset = 16; // on the grey between the top bar and the footer: above the tabs, below the cards
constexpr int kPaneGap = 12; // between the pieces on the grey: the preview card, its scroll bar and the edit card
constexpr int kCardPadding = 12; // inside a card: above and below the section picker
constexpr int kPopupPadding = 12; // inside the editor under "Sort order" and the chip popup
constexpr int kPanelInset = 14; // from a box's edge to what is in it; also above and below in the Visual part box
constexpr int kPanelTopInset = 12; // above what is in the preview box and the field buttons' box
constexpr int kBlockGap = 10; // between blocks in the Visual view's part box: rule, list, setting
constexpr int kCodeSectionGap = 8; // above each part of the Code view
constexpr int kCodeBlockGap = 6; // in the Code view, above each header or label line after the first, so that a line stands closer to its own right end, and above the labels' setting
constexpr int kLabelGap = 8; // between a label and its box: "Name", "Sort order"
constexpr int kBarControlHeight = 30; // the tabs over the two cards, OK and Cancel
constexpr int kEditBoxHeight = 26; // a box of one line: the preset's name, the sort order, the Code view's boxes; "3 splits"

// The tabs over a card ([Visual | Code], [Playlist | Samples]).
constexpr int kTabPadding = 14; // left and right of a tab's icon and name
constexpr int kTabMarkGap = 6; // between a tab's icon and its name
constexpr int kTabUnderline = 2; // the accent line under the name of the tab in use
constexpr int kTabBehindDrop = 2; // how much lower the top of the tab not in use is

// The section picker at the top of the edit card: Header, Cover, Labels row.
constexpr int kPickerItemHeight = 48;
constexpr int kPickerItemGap = 4; // between its items
constexpr int kPickerItemPad = 8; // inside an item: around its colour bar, its name and its state

// Rows.
constexpr int kRowHeight = 36; // a closed row of the Visual view, the image row
constexpr int kAddRowHeight = 30; // the button that adds a line, under the rows
constexpr int kSettingRowHeight = 30; // a setting under the lines (the labels' setting), its first line
constexpr int kSettingTextGap = 10; // between a setting's tick and its name
constexpr int kTickSize = 16;
constexpr int kTickLeft = 22; // from a Visual row's left edge
constexpr int kTickHitMargin = 4; // the tick takes presses this far around it, in the Visual view
constexpr int kCodeTickHitMargin = 3; // the same in the Code view
constexpr int kRemoveButtonWidth = 26;
constexpr int kLineNameWidth = 96; // a cover text line's name box, in either view

// The text in an edit box, from the box's edges.
constexpr int kEditTextLeft = 6; // a pattern box, the chip popup's boxes
constexpr int kEditTextRight = 4;
constexpr int kNameTextLeft = 7; // the name box on the top bar
constexpr int kNameTextRight = 5;

// Chips.
constexpr int kChipGap = 4; // between the chips of the open line
constexpr int kFieldButtonGap = 6; // between the field buttons
constexpr int kChipAreaPad = 8; // inside the box of the open line's chips

// A chip that drops down a choice: the cover's unit, the sort order.
constexpr int kDropChipPadding = 18; // added to the text width, beside the arrow
constexpr int kDropChipTextLeft = 9;
constexpr int kDropChipArrowWidth = 14;
constexpr int kDropChipArrowInset = 3; // from the right edge
constexpr int kDropChipTriangle = 8;

// Popups on the editor window.
constexpr int kPopupMargin = 8; // kept from the window's edges
constexpr int kPopupStartHeight = 120; // before the popup has measured what it holds
constexpr int kChipPopupOffset = 4; // the chip popup, below its chip (or above)
constexpr int kSortPopupOffset = 6; // the editor under "Sort order", below its chip
constexpr int kChipPopupWidth = 280;
constexpr int kSortPopupWidth = 480;

} // namespace spacing
