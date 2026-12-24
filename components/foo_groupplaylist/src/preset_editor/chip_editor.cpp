#include "stdafx.h"

#include "preset_editor/chip_editor.h"
#include "preset_editor/chip_layout.h"
#include "preset_editor/chip_parts.h"
#include "controls/popup_parts.h"
#include "controls/ui_spacing.h"
#include "language/ui_language.h"

// The chip editor's drawing, its edit boxes and the changes to the chips; the mouse is in chip_editor_mouse.cpp.

using namespace chip_parts;

void ChipEditor::Create(HWND parent, const Options& options) {
	m_options = options;
	const UiFonts& fonts = m_host.Fonts();
	const DWORD style = WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL;
	CRect none;
	m_text.Create(m_lines, none, nullptr, style, 0, 4);
	m_text.SetFont(fonts.code);
	if (options.textPopup) {
		m_popup.Create(parent, this, false);
		m_before.Create(m_popup, none, nullptr, style, 0, 2);
		m_after.Create(m_popup, none, nullptr, style, 0, 3);
		m_before.SetFont(fonts.normal);
		m_after.SetFont(fonts.normal);
	}
	if (options.ownsKeys) {
		// A press on the popup beside its boxes leaves the cursor in them: they alone take the keys.
		m_popup.SetTakesFocus(false);
		const auto own = [&](HWND edit, std::function<void(bool)> end, CMessageMap* more = nullptr) {
			if (!edit) return;
			auto keys = std::make_unique<CEditPPHooks>(more, kPopupBoxes);
			keys->onEnterKey = [end] { end(true); };
			keys->onEscKey = [end] { end(false); };
			keys->SubclassWindow(edit);
			m_keys.push_back(std::move(keys));
		};
		own(m_text, [this](bool apply) { EndChipText(apply); });
		own(m_before, [this](bool apply) { ClosePopup(apply); }, this);
		own(m_after, [this](bool apply) { ClosePopup(apply); }, this);
	}
	PaletteChanged();
}

void ChipEditor::PaletteChanged() {
	if (m_popup.m_hWnd) m_popup.SetTipLook(EditorTipLook(m_host.Fonts(), m_host.Palette()));
}

HBRUSH ChipEditor::EditColors(HDC dc) {
	const UiPalette& palette = m_host.Palette();
	if (m_editBrushColor != palette.box) {
		if (!m_editBrush.IsNull()) m_editBrush.DeleteObject();
		m_editBrush.CreateSolidBrush(palette.box);
		m_editBrushColor = palette.box;
	}
	SetTextColor(dc, palette.text);
	SetBkColor(dc, palette.box);
	return m_editBrush;
}

void ChipEditor::BeginLayout() {
	m_textPlace = m_pickedBox = CRect();
	m_pickedPlaces.clear();
	m_targets.clear();
}

int ChipEditor::ComposeChips(Scene& scene, CDCHandle dc, const ChipBox& box) {
	const UiPalette& palette = m_host.Palette();
	const UiFonts& fonts = m_host.Fonts();
	const size_t line = box.line;
	const std::string* pattern = m_host.PatternOf(line);
	const std::vector<PatternChip> chips = pattern ? ChipsOfPattern(*pattern) : std::vector<PatternChip>();
	const bool picked = box.use == ChipBox::Use::Picked;
	const std::optional<size_t> selectedChip = picked ? m_host.PickedChip() : std::nullopt;

	std::vector<std::vector<UiChipPart>> labels;
	std::vector<UiChipLook> looks;
	std::vector<int> widths;
	for (size_t index = 0; index < chips.size(); ++index) {
		looks.push_back(LookOf(chips[index], chips[index].kind == PatternChip::Kind::Field && m_host.FieldDiffers(line, chips[index].text)));
		labels.push_back(ChipParts(chips[index], selectedChip == index, dc, fonts));
		widths.push_back(UiChipWidth(dc, fonts, labels.back(), looks.back()));
	}
	const int pad = fonts.Px(spacing::kChipAreaPad);
	const int chipHeight = UiChipHeight(fonts);
	const int areaLeft = box.left + pad;
	const int areaRight = box.right - pad - box.rightInset;
	const std::vector<ChipRect> rects = WrapChips(widths, areaLeft, areaRight, box.top + pad, chipHeight, fonts.Px(spacing::kChipGap), box.toEnd);
	std::vector<CRect> places;
	for (const ChipRect& rect : rects) places.emplace_back(rect.left, rect.top, rect.right, rect.bottom);
	const int chipsBottom = places.empty() ? box.top + pad + chipHeight : static_cast<int>(places.back().bottom);
	const CRect area(box.left, box.top, box.right, (std::max)(box.top + box.minHeight, chipsBottom + pad));

	const bool dropsOn = DropsOn(line);
	if (box.use != ChipBox::Use::Fixed) m_targets.push_back({ line, box.takesBar, false, RectOf(area), chips.size(), rects });
	if (box.edgeWidth > 0) {
		const COLORREF edge = dropsOn ? palette.chipSelected : box.edge;
		const int edgeWidth = dropsOn ? 1 : box.edgeWidth;
		scene.Draw([=, &fonts, &palette](CDCHandle target) { FillRoundRect(target, area, fonts.Px(spacing::kRadius), palette.box, edge, false, edgeWidth); });
	}
	if (box.use == ChipBox::Use::Other) scene.Hit(area, kPickBox, line);
	if (chips.empty() && !box.emptyHint.empty()) {
		const std::wstring hint = box.emptyHint;
		const UINT align = box.toEnd ? DT_RIGHT : DT_LEFT;
		scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawTextIn(target, fonts.normal, palette.muted, hint, CRect(area.left + fonts.Px(10), area.top, area.right - fonts.Px(10), area.bottom), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | align); });
	}
	if (picked) {
		m_pickedBox = area;
		m_pickedPlaces = places;
	}
	for (size_t index = 0; index < chips.size(); ++index) {
		const CRect place = places[index];
		const std::vector<UiChipPart>& label = labels[index];
		const UiChipLook look = looks[index];
		const bool faded = m_dragging && m_pressedChip == ChipSpot{ line, index };
		const bool off = box.off;
		if (!picked) {
			scene.Draw([=, &fonts, &palette](CDCHandle target) {
				DrawUiChip(target, palette, fonts, place, label, look, false, false, false, off);
				if (faded) FadeRect(target, place, palette.box, 160);
			});
			if (box.use == ChipBox::Use::Other) scene.Hit(place, kPickBox, line, index + 1);
			continue;
		}
		const bool selected = selectedChip == index || m_popupChip == index;
		const bool removeHot = m_lines.IsHot(kChipRemove, index);
		const bool hot = removeHot || m_lines.IsHot(kChip, index);
		scene.Draw([=, &fonts, &palette](CDCHandle target) {
			DrawUiChip(target, palette, fonts, place, label, look, selected, hot, removeHot, off);
			if (faded) FadeRect(target, place, palette.box, 160);
		});
		// No tooltip while a chip's popup is open: it would cover the popup's Before box.
		const std::wstring tip = chips[index].kind == PatternChip::Kind::Field && m_popupChip == SIZE_MAX
			? FieldTip(chips[index].text, FieldNote(look == UiChipLook::PerTrack)) : std::wstring();
		scene.Hit(place, kChip, index, 0, true, tip, true);
		scene.Hit(UiChipRemoveRect(fonts, place), kChipRemove, index);
		if (selectedChip != index || look != UiChipLook::Text) continue;
		// The slot of a text chip: its edit box goes in it.
		const std::vector<CRect> parts = UiChipPartPlaces(dc, fonts, place, label, look);
		CRect slot = parts[1];
		slot.DeflateRect(fonts.Px(3), 1);
		m_textPlace = slot;
		scene.Hit(parts[1], kChipSlot, index, 2);
	}
	if (dropsOn && places.empty()) {
		DrawChipDrop(scene, box.toEnd ? areaRight - fonts.Px(2) : areaLeft, box.top + pad, box.top + pad + chipHeight);
	} else if (dropsOn) {
		const bool after = m_drop->place >= places.size();
		const CRect& chip = after ? places.back() : places[m_drop->place];
		DrawChipDrop(scene, after ? chip.right + fonts.Px(2) : chip.left - fonts.Px(4), chip.top, chip.bottom);
	}
	return area.bottom;
}

void ChipEditor::DrawChipDrop(Scene& scene, int x, int top, int bottom) const {
	const UiFonts& fonts = m_host.Fonts();
	const CRect drop(x, top - fonts.Px(2), x + fonts.Px(2), bottom + fonts.Px(2));
	const COLORREF color = m_host.Palette().chipSelected;
	scene.Draw([=](CDCHandle target) { target.FillSolidRect(drop, color); });
}

int ChipEditor::ComposeItems(Scene& scene, CDCHandle dc, CanvasPane& pane, const ItemLayout& layout, const std::vector<ItemRow>& rows) {
	const UiPalette& palette = m_host.Palette();
	const UiFonts& fonts = m_host.Fonts();
	const int left = layout.left + layout.labelWidth;
	const auto isButton = [](const Item& item) { return item.kind == Item::Kind::MoreFields || item.kind == Item::Kind::TypeText; };
	const auto lookOf = [](const Item& item) { return item.kind != Item::Kind::Field ? UiChipLook::Text : item.differs ? UiChipLook::PerTrack : UiChipLook::Field; };
	const auto textOf = [](const Item& item) {
		switch (item.kind) {
		case Item::Kind::Field: return Wide(ShortFieldName(item.text));
		case Item::Kind::Text: return QuotedText(item.text);
		case Item::Kind::MoreFields: return TrW("More fields...");
		default: return TrW("Type text");
		}
	};
	const COLORREF ground = layout.ground;
	m_items.clear();
	int y = layout.top;
	for (const ItemRow& row : rows) {
		const std::wstring name = row.name;
		const CRect namePlace(layout.left, y, left, y + layout.rowHeight);
		scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawTextIn(target, fonts.normal, palette.muted, name, namePlace, DT_SINGLELINE | DT_VCENTER); });
		std::vector<int> widths;
		for (const Item& item : row.items) {
			widths.push_back(isButton(item) ? TextWidth(dc, fonts.normal, textOf(item)) + fonts.Px(18) : UiPaletteChipWidth(dc, fonts, textOf(item), lookOf(item)));
		}
		// Without wrapping: the items from here to a last button are left out.
		size_t leftOut = row.items.size();
		const bool endsInButton = !row.items.empty() && isButton(row.items.back());
		if (!layout.wraps) {
			const std::vector<int> before(widths.begin(), widths.end() - (endsInButton ? 1 : 0));
			leftOut = ButtonsThatFit(before, endsInButton ? widths.back() : 0, layout.gap, layout.right - left);
		}
		int x = left;
		for (size_t index = 0; index < row.items.size(); ++index) {
			const Item& item = row.items[index];
			const size_t number = m_items.size();
			m_items.push_back(item);
			if (index >= leftOut && !(endsInButton && index + 1 == row.items.size())) continue;
			if (layout.wraps && x > left && x + widths[index] > layout.right) {
				x = left;
				y += layout.rowHeight + layout.gap;
			}
			const CRect cell(x, y, x + widths[index], y + layout.rowHeight);
			x = cell.right + layout.gap;
			const std::wstring text = textOf(item);
			const bool enabled = item.enabled;
			const bool hot = enabled && pane.IsHot(kItem, number);
			if (isButton(item)) {
				const bool pressed = enabled && pane.IsPressed(kItem, number);
				scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawUiButton(target, palette, fonts, cell, text, UiButtonLook::Normal, hot, enabled, nullptr, pressed); });
				scene.Hit(cell, kItem, number, 0, enabled);
				continue;
			}
			const int chipHeight = UiChipHeight(fonts);
			const CRect place(cell.left, cell.top + (cell.Height() - chipHeight) / 2, cell.right, cell.top + (cell.Height() + chipHeight) / 2);
			const UiChipLook look = lookOf(item);
			const bool faded = m_dragging && m_pressedItem && m_pressedItem->index == number;
			scene.Draw([=, &fonts, &palette](CDCHandle target) {
				DrawUiPaletteChip(target, palette, fonts, place, text, look, hot, enabled);
				if (faded) FadeRect(target, place, ground, 160);
			});
			// A field's tooltip waits the hover time, as Windows' tooltips do.
			scene.Hit(place, kItem, number, 0, enabled, item.kind == Item::Kind::Field ? FieldTip(item.text, FieldNote(item.differs)) : std::wstring(), true);
		}
		y += layout.rowHeight + layout.gap;
	}
	return y;
}

// The box takes the chip's text only when the line, the chip or the chip's text changed (m_textFor), so a new layout
// never writes over what is being typed.
void ChipEditor::LoadText() {
	// The lines pane lays out once while it is made, before the box is.
	const size_t line = m_host.PickedLine();
	if (!m_text.m_hWnd || !m_host.PatternOf(line)) return;
	const std::vector<PatternChip> chips = PickedChips();
	const std::optional<size_t> chip = m_host.PickedChip();
	const bool textChip = !m_host.PickedInCode() && chip && *chip < chips.size() && chips[*chip].kind == PatternChip::Kind::Text;
	const std::string textKey = textChip ? std::to_string(line) + ":" + std::to_string(*chip) + ":" + chips[*chip].text : std::string();
	if (textKey == m_textFor) return;
	m_textFor = textKey;
	m_textLine = m_textChip = SIZE_MAX;
	pfc::vartoggle_t<bool> loading(m_loading, true);
	uSetWindowText(m_text, textChip ? chips[*chip].text.c_str() : "");
	if (!textChip) return;
	m_textLine = line;
	m_textChip = *chip;
}

void ChipEditor::Placed() {
	if (!m_text.m_hWnd) return;
	// A scroll moves the boxes under a chip being dragged.
	AimDrop();
	m_lines.PlaceChild(m_text, m_textPlace, !m_textPlace.IsRectEmpty());
	// The popup stays under its chip as the lines scroll or the window changes size.
	if (PopupOpen()) PlaceUnderChip();
}

// The text typed in a text chip goes in when its box loses the cursor: a press anywhere else, or Enter.
bool ChipEditor::Command(UINT code, HWND control) {
	if (!m_text.m_hWnd || control != m_text.m_hWnd) return false;
	if (code == EN_KILLFOCUS) CommitText();
	return true;
}

std::optional<std::string> ChipEditor::PendingText() const {
	if (m_loading || !m_text.m_hWnd || m_textLine != m_host.PickedLine()) return std::nullopt;
	const std::vector<PatternChip> chips = PickedChips();
	if (m_textChip >= chips.size() || chips[m_textChip].kind != PatternChip::Kind::Text) return std::nullopt;
	std::string text = WindowText(m_text);
	return text == OneLine(chips[m_textChip].text) ? std::nullopt : std::optional<std::string>(std::move(text));
}

void ChipEditor::CommitText() {
	const std::optional<std::string> text = PendingText();
	if (!text) return;
	std::vector<PatternChip> chips = PickedChips();
	chips[m_textChip].text = *text;
	ForgetSource(chips[m_textChip]);
	SetChips(std::move(chips), m_textChip);
}

bool ChipEditor::EndChipText(bool apply) {
	if (!m_text.m_hWnd || ::GetFocus() != m_text.m_hWnd) return false;
	if (!apply) {
		const std::vector<PatternChip> chips = PickedChips();
		pfc::vartoggle_t<bool> loading(m_loading, true);
		if (m_textChip < chips.size()) uSetWindowText(m_text, chips[m_textChip].text.c_str());
	}
	m_lines.SetFocus();
	return true;
}

bool ChipEditor::ChipTextHasPoint(CPoint screen) const {
	if (!m_text.m_hWnd || !m_text.IsWindowVisible()) return false;
	CRect place;
	m_text.GetWindowRect(place);
	return place.PtInRect(screen) != FALSE;
}

void ChipEditor::FocusText(Caret caret) {
	const std::vector<PatternChip> chips = PickedChips();
	const std::optional<size_t> chip = m_host.PickedChip();
	if (!chip || *chip >= chips.size() || chips[*chip].kind != PatternChip::Kind::Text) return;
	m_lines.Relayout();
	m_text.SetFocus();
	const int end = m_text.GetWindowTextLength();
	if (caret == Caret::All) m_text.SetSel(0, -1);
	else if (caret == Caret::Start) m_text.SetSel(0, 0);
	else m_text.SetSel(end, end);
}

std::vector<PatternChip> ChipEditor::PickedChips() const {
	const std::string* pattern = m_host.PatternOf(m_host.PickedLine());
	return pattern ? ChipsOfPattern(*pattern) : std::vector<PatternChip>();
}

void ChipEditor::SetChips(std::vector<PatternChip> chips, std::optional<size_t> selected, bool typed) {
	m_host.PickedChip() = WriteChips(*m_host.PatternOf(m_host.PickedLine()), chips, selected);
	m_host.ChipsChanged(typed);
}

void ChipEditor::InsertChips(std::vector<PatternChip> inserted) {
	const size_t line = m_host.PickedLine();
	std::string* pattern = m_host.PatternOf(line);
	if (inserted.empty() || !pattern) return;
	const size_t count = PickedChips().size();
	const std::optional<size_t> chip = m_host.PickedChip();
	m_host.ChipsPutIn(line, PutChips(*pattern, chip && *chip < count ? *chip + 1 : count, std::move(inserted)));
}

// The popup under a field chip: the "Before" and "After" boxes, and a note on when they show.
int ChipEditor::ComposeCanvas(CanvasPane&, Scene& scene, CDCHandle dc, int width) {
	const UiPalette& palette = m_host.Palette();
	const UiFonts& fonts = m_host.Fonts();
	const int pad = fonts.Px(spacing::kPopupPadding);
	const std::wstring names[2] = { TrW("Before"), TrW("After") };
	const int labelWidth = (std::max)(TextWidth(dc, fonts.normal, names[0]), TextWidth(dc, fonts.normal, names[1])) + fonts.Px(10);
	const int boxHeight = fonts.Px(28);
	int y = pad;
	for (int index = 0; index < 2; ++index) {
		const CRect label(pad, y, pad + labelWidth, y + boxHeight);
		const CRect frame(label.right, y, width - pad, y + boxHeight);
		const std::wstring name = names[index];
		scene.Draw([=, &fonts, &palette](CDCHandle target) {
			DrawTextIn(target, fonts.normal, palette.text, name, label, DT_SINGLELINE | DT_VCENTER);
			FillRoundRect(target, frame, fonts.Px(spacing::kSmallRadius), palette.box, palette.buttonBorder);
		});
		(index == 0 ? m_beforePlace : m_afterPlace) = CRect(frame.left + fonts.Px(spacing::kEditTextLeft), frame.top + (boxHeight - fonts.lineHeight) / 2, frame.right - fonts.Px(spacing::kEditTextRight), frame.top + (boxHeight + fonts.lineHeight) / 2);
		y = frame.bottom + fonts.Px(6);
	}
	const std::wstring note = TrW("Shows only when the field has a value");
	const int noteHeight = WrappedTextHeight(dc, fonts.caption, note, width - 2 * pad);
	const CRect notePlace(pad, y, width - pad, y + noteHeight);
	scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawTextIn(target, fonts.caption, palette.muted, note, notePlace, DT_WORDBREAK); });
	const int bottom = notePlace.bottom + pad;
	DrawPopupEdge(scene, palette, width, bottom);
	return bottom;
}

void ChipEditor::CanvasPlaced(CanvasPane& pane) {
	pane.PlaceChild(m_before, m_beforePlace, !m_beforePlace.IsRectEmpty());
	pane.PlaceChild(m_after, m_afterPlace, !m_afterPlace.IsRectEmpty());
	FitPopup(pane);
}

void ChipEditor::CanvasCommand(CanvasPane&, UINT code, int, HWND) {
	if (code == EN_CHANGE && !m_loading) ApplyPopup();
	if (code == EN_KILLFOCUS && PopupOpen() && FocusLeftPopup(m_popup)) ClosePopup(true);
}

bool ChipEditor::LeavesPopup(UINT key) const {
	return key == VK_TAB && ::GetFocus() == (GetKeyState(VK_SHIFT) < 0 ? m_before.m_hWnd : m_after.m_hWnd);
}

UINT ChipEditor::OnPopupDlgCode(LPMSG message) {
	if (message && message->message == WM_KEYDOWN && LeavesPopup(static_cast<UINT>(message->wParam))) return DLGC_WANTMESSAGE;
	SetMsgHandled(FALSE);
	return 0;
}

void ChipEditor::OnPopupKey(UINT key, UINT, UINT) {
	if (!LeavesPopup(key)) {
		SetMsgHandled(FALSE);
		return;
	}
	const HWND dialog = ::GetAncestor(m_lines, GA_ROOT);
	// From a window on the lines pane: Windows finds nothing before a pane that takes no Tab itself.
	const HWND next = ::GetNextDlgTabItem(dialog, m_text, GetKeyState(VK_SHIFT) < 0);
	::SendMessage(dialog, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(next), TRUE);
}

void ChipEditor::OpenPopup(size_t chip) {
	const std::vector<PatternChip> chips = PickedChips();
	if (!m_popup.m_hWnd || chip >= chips.size() || chip >= m_pickedPlaces.size() || chips[chip].kind != PatternChip::Kind::Field) return;
	m_popupLine = m_host.PickedLine();
	m_popupChip = chip;
	m_popupPattern = *m_host.PatternOf(m_popupLine);
	{
		pfc::vartoggle_t<bool> loading(m_loading, true);
		uSetWindowText(m_before, chips[chip].before.c_str());
		uSetWindowText(m_after, chips[chip].after.c_str());
	}
	PlaceUnderChip();
	m_popup.ShowWindow(SW_SHOWNOACTIVATE);
	m_popup.Relayout();
	// Placed again at the height its layout gave it, above the chip if it does not fit below.
	PlaceUnderChip();
	m_before.SetFocus();
	m_before.SetSel(0, -1);
	m_host.ChipPicked();
}

void ChipEditor::PlaceUnderChip() {
	if (m_popupChip >= m_pickedPlaces.size()) return;
	PlacePopup(m_popup, m_lines, m_pickedPlaces[m_popupChip], m_host.Fonts().Px(spacing::kChipPopupWidth), m_host.Fonts());
}

void ChipEditor::ApplyPopup() {
	if (!PopupOpen() || m_popupLine != m_host.PickedLine() || !m_host.PatternOf(m_popupLine)) return;
	std::vector<PatternChip> chips = PickedChips();
	if (m_popupChip >= chips.size() || chips[m_popupChip].kind != PatternChip::Kind::Field) return;
	PatternChip& chip = chips[m_popupChip];
	const std::string before = WindowText(m_before);
	const std::string after = WindowText(m_after);
	const bool newBefore = before != OneLine(chip.before);
	const bool newAfter = after != OneLine(chip.after);
	if (!newBefore && !newAfter) return;
	if (newBefore) chip.before = before;
	if (newAfter) chip.after = after;
	// Typed and taken out again, the field hides when empty as it did when the popup opened.
	const std::vector<PatternChip> opened = ChipsOfPattern(m_popupPattern);
	const bool hidOpened = m_popupChip < opened.size() && opened[m_popupChip].hidesWhenEmpty;
	chip.hidesWhenEmpty = !before.empty() || !after.empty() || hidOpened;
	ForgetSource(chip);
	SetChips(std::move(chips), m_popupChip, true);
	// The chip may have moved to another row as it grew.
	PlaceUnderChip();
}

void ChipEditor::ClosePopup(bool apply) {
	if (!PopupOpen()) return;
	const HWND focus = ::GetFocus();
	const bool hadFocus = focus == m_before.m_hWnd || focus == m_after.m_hWnd;
	const size_t line = m_popupLine;
	const size_t chip = m_popupChip;
	m_popupLine = m_popupChip = SIZE_MAX;
	m_closedChip = chip;
	m_closedTime = GetMessageTime();
	m_popup.ShowWindow(SW_HIDE);
	if (hadFocus) m_lines.SetFocus();
	std::string* pattern = m_host.PatternOf(line);
	if (!apply && line == m_host.PickedLine() && pattern && *pattern != m_popupPattern) {
		*pattern = m_popupPattern;
		m_host.PickedChip() = chip;
		m_host.ChipsChanged(false);
		return;
	}
	m_host.ChipPicked();
}
