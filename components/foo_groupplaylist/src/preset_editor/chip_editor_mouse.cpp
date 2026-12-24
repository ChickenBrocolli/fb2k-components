#include "stdafx.h"

#include "preset_editor/chip_editor.h"
#include "preset_editor/chip_parts.h"
#include "preset_editor/pattern_tools.h"
#include "language/ui_language.h"

// The chip editor's mouse: presses on chips and buttons, their drags, and what each does.

using namespace chip_parts;

namespace {

CPoint ScreenOf(const CanvasPane& pane, CPoint point) {
	CPoint screen(point.x, point.y - pane.ScrollTop());
	pane.ClientToScreen(&screen);
	return screen;
}

// Whether the pointer went farther than Windows lets it slip before a press is a drag.
bool MovedAway(CPoint from, CPoint to) {
	return std::abs(to.x - from.x) >= GetSystemMetrics(SM_CXDRAG) || std::abs(to.y - from.y) >= GetSystemMetrics(SM_CYDRAG);
}

double NowMs() { return static_cast<double>(GetTickCount64()); }

PatternChip ChipOfItem(const ChipEditor::Item& item) {
	return item.kind == ChipEditor::Item::Kind::Field ? FieldChip(item.text) : TextChip(item.text);
}

} // namespace

bool ChipEditor::Mouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint point, const SceneHit* hit) {
	switch (event) {
	case CanvasPane::Mouse::Down:
		Press(pane, point, hit);
		return false;
	case CanvasPane::Mouse::Move:
		return Move(pane, point);
	case CanvasPane::Mouse::Up:
		return Release(pane, hit);
	case CanvasPane::Mouse::Double:
		if (!hit || hit->action != kChip) return false;
		FocusText();
		return true;
	case CanvasPane::Mouse::Cancel:
		return Cancel();
	default:
		return false;
	}
}

void ChipEditor::Press(CanvasPane& pane, CPoint point, const SceneHit* hit) {
	m_pressedChip.reset();
	m_pressedItem.reset();
	m_dragging = false;
	m_drop.reset();
	m_pressPoint = point;
	EndDrag();
	// The press that closed a chip's popup on that chip leaves it closed.
	m_skipOpen = hit && hit->action == kChip && m_closedChip == hit->a && m_closedTime == GetMessageTime();
	m_closedChip.reset();
	if (!hit) return;
	if (hit->action == kItem && hit->a < m_items.size()) {
		const Item& item = m_items[hit->a];
		if (item.kind == Item::Kind::Field || item.kind == Item::Kind::Text) m_pressedItem = PressedItem{ hit->a, item, &pane, hit->rect };
	} else if (hit->action == kChip) {
		m_pressedChip = ChipSpot{ m_host.PickedLine(), hit->a };
		m_host.PickedChip() = hit->a;
		m_host.ChipPicked();
	} else if (hit->action == kPickBox && hit->b > 0) {
		// A chip of a line that is not picked: a drag takes it from there, a click picks it with its line (Act).
		m_pressedChip = ChipSpot{ hit->a, hit->b - 1 };
	}
}

bool ChipEditor::Move(CanvasPane& pane, CPoint point) {
	if (!m_pressedChip && (!m_pressedItem || m_pressedItem->pane != &pane)) return false;
	if (!m_dragging && !MovedAway(m_pressPoint, point)) return true;
	const UiPalette* palette = &m_host.Palette();
	const UiFonts* fonts = &m_host.Fonts();
	if (m_pressedItem) {
		const Item& item = m_pressedItem->item;
		if (!m_dragging) {
			m_dragging = true;
			const std::wstring text = item.kind == Item::Kind::Field ? Wide(ShortFieldName(item.text)) : QuotedText(item.text);
			const UiChipLook look = LookOf(ChipOfItem(item), item.differs);
			StartGhost(pane, m_pressedItem->place, m_pressPoint, [=](CDCHandle dc, const CRect& rect) {
				dc.FillSolidRect(rect, palette->box);
				DrawUiPaletteChip(dc, *palette, *fonts, rect, text, look, true, true);
			});
			pane.Relayout();
		}
		DragTo(pane, point, ChipOfItem(item), std::nullopt);
		return true;
	}
	const std::string* pattern = m_host.PatternOf(m_pressedChip->line);
	const std::vector<PatternChip> chips = pattern ? ChipsOfPattern(*pattern) : std::vector<PatternChip>();
	if (m_pressedChip->chip >= chips.size()) return true;
	const PatternChip chip = chips[m_pressedChip->chip];
	if (!m_dragging) {
		m_dragging = true;
		const UiChipLook look = LookOf(chip, chip.kind == PatternChip::Kind::Field && m_host.FieldDiffers(m_pressedChip->line, chip.text));
		StartGhost(pane, ChipPlace(*m_pressedChip), m_pressPoint, [=](CDCHandle dc, const CRect& rect) {
			dc.FillSolidRect(rect, palette->box);
			DrawUiChip(dc, *palette, *fonts, rect, ChipParts(chip, false, dc, *fonts), look, false, true, false);
		});
		pane.Relayout();
	}
	DragTo(pane, point, chip, m_pressedChip->line);
	return true;
}

bool ChipEditor::Release(CanvasPane& pane, const SceneHit* hit) {
	const std::optional<ChipSpot> chip = std::exchange(m_pressedChip, std::nullopt);
	const std::optional<PressedItem> item = std::exchange(m_pressedItem, std::nullopt);
	const std::optional<ChipDrop> drop = std::exchange(m_drop, std::nullopt);
	const bool dragging = std::exchange(m_dragging, false);
	const std::optional<OpenSpot> before = EndDrag();
	if (dragging) {
		// The button was drawn faded during the drag.
		if (item && item->pane != &m_lines) item->pane->Relayout();
		std::string* to = drop ? m_host.PatternOf(drop->line) : nullptr;
		std::string* from = chip ? m_host.PatternOf(chip->line) : nullptr;
		if (to && item) m_host.ChipsPutIn(drop->line, PutChips(*to, drop->place, { ChipOfItem(item->item) }));
		else if (to && from) m_host.ChipsPutIn(drop->line, MoveChip(*from, chip->chip, *to, drop->place));
		else PutBack(before);
		return true;
	}
	if (item) {
		if (hit && hit->action == kItem && hit->a == item->index) Act(pane, *hit);
		return true;
	}
	if (!hit || hit->action < kFirstAction) return false;
	const bool onPressed = chip && *chip == ChipSpot{ m_host.PickedLine(), hit->a };
	if (hit->action == kChip) {
		if (onPressed && !m_skipOpen) OpenPopup(hit->a);
		return true;
	}
	// The press on a text chip opened it, so by the release the slot of its text is under the pointer.
	if (pane.IsClick() || (onPressed && hit->action == kChipSlot)) Act(pane, *hit);
	return true;
}

// A press ended without its release (the mouse went to another window): whatever it dragged goes back.
bool ChipEditor::Cancel() {
	if (!m_pressedChip && !m_pressedItem) return false;
	CanvasPane* const pane = m_pressedItem ? m_pressedItem->pane : nullptr;
	m_pressedChip.reset();
	m_pressedItem.reset();
	m_dragging = false;
	m_drop.reset();
	PutBack(EndDrag());
	if (pane && pane != &m_lines) pane->Relayout();
	return true;
}

void ChipEditor::Act(CanvasPane& pane, const SceneHit& hit) {
	switch (hit.action) {
	case kChipSlot:
		m_text.SetFocus();
		return;
	case kChipRemove: {
		std::vector<PatternChip> chips = PickedChips();
		if (hit.a >= chips.size()) return;
		chips.erase(chips.begin() + static_cast<std::ptrdiff_t>(hit.a));
		const std::optional<size_t> selected = chips.empty() ? std::nullopt : std::optional<size_t>((std::min)(hit.a, chips.size() - 1));
		SetChips(std::move(chips), selected);
		return;
	}
	case kPickBox:
		m_host.PickLine(hit.a, hit.b > 0 ? std::optional<size_t>(hit.b - 1) : std::nullopt);
		return;
	case kItem:
		if (hit.a < m_items.size()) PressItem(pane, Item(m_items[hit.a]), hit.rect);
		return;
	default:
		return;
	}
}

void ChipEditor::PressItem(CanvasPane& pane, const Item& item, const CRect& place) {
	const bool inCode = m_host.PickedInCode();
	switch (item.kind) {
	case Item::Kind::Field:
		if (inCode) m_host.InsertCode("%" + item.text + "%");
		else InsertChips({ FieldChip(item.text) });
		return;
	case Item::Kind::Text:
		if (inCode) m_host.InsertCode(PatternOfChip(TextChip(item.text)));
		else InsertChips({ TextChip(item.text) });
		return;
	case Item::Kind::TypeText: {
		// Beside a text chip the cursor goes in that chip instead: two text chips side by side read back as one.
		const std::vector<PatternChip> chips = PickedChips();
		const std::optional<size_t> chip = m_host.PickedChip();
		const size_t at = chip && *chip < chips.size() ? *chip + 1 : chips.size();
		const bool textBefore = at > 0 && chips[at - 1].kind == PatternChip::Kind::Text;
		const bool textAfter = at < chips.size() && chips[at].kind == PatternChip::Kind::Text;
		if (textBefore || textAfter) {
			m_host.PickedChip() = textBefore ? at - 1 : at;
			m_host.ChipPicked();
			FocusText(textBefore ? Caret::End : Caret::Start);
			return;
		}
		InsertChips({ TextChip(Tr("Text")) });
		FocusText();
		return;
	}
	case Item::Kind::MoreFields: {
		const std::optional<std::string> field = ChooseFieldFromList(pane, place, inCode, m_options.groupValues, m_host.Palette(), m_host.Fonts());
		if (!field) return;
		if (inCode) {
			m_host.InsertCode(*field);
			return;
		}
		std::vector<PatternChip> chips = ChipsOfPattern(*field);
		for (PatternChip& chip : chips) {
			if (chip.kind != PatternChip::Kind::Field) continue;
			chip.hidesWhenEmpty = true;
			ForgetSource(chip);
		}
		InsertChips(std::move(chips));
		return;
	}
	}
}

CRect ChipEditor::ChipPlace(const ChipSpot& chip) const {
	for (const ChipTarget& target : m_targets) {
		if (target.line != chip.line || chip.chip >= target.chips.size()) continue;
		const ChipRect& place = target.chips[chip.chip];
		return CRect(place.left, place.top, place.right, place.bottom);
	}
	return CRect();
}

void ChipEditor::DragTo(CanvasPane& pane, CPoint point, const PatternChip& chip, std::optional<size_t> from) {
	const CPoint screen = ScreenOf(pane, point);
	m_ghost.MoveTo(CPoint(screen.x - m_ghostOffset.x, screen.y - m_ghostOffset.y));
	m_dragged = Dragged{ chip, from, screen };
	if (MovedAway(m_openedAt, screen)) m_dragOpen.PointerMoved();
	AimDrop();
}

void ChipEditor::AimDrop() {
	if (!m_dragged) return;
	const std::optional<CPoint> at = m_lines.ContentAt(m_dragged->at);
	const std::optional<ChipDrop> drop = at ? ChipDropAt(m_targets, at->x, at->y, m_dragged->chip, m_dragged->from) : std::nullopt;
	if (m_dragOpen.Over(ClosedLineOf(m_targets, drop), NowMs())) SetOpenTimer();
	if (drop == m_drop) return;
	m_drop = drop;
	m_lines.Relayout();
}

void ChipEditor::SetOpenTimer() {
	if (!m_lines.m_hWnd) return;
	if (const std::optional<double> left = m_dragOpen.Left(NowMs())) m_lines.SetTimer(kOpenTimer, static_cast<UINT>(std::ceil(*left)));
	else m_lines.KillTimer(kOpenTimer);
}

void ChipEditor::Timer(UINT_PTR timer) {
	if (timer != kOpenTimer) return;
	if (const std::optional<size_t> line = m_dragOpen.Take(NowMs(), m_host.OpenNow())) {
		m_host.OpenForDrag(*line);
		// That layout moved the rows and only then found where the chip goes among them (Placed): lay out again to show it.
		m_lines.Relayout();
		m_dragOpen.Opened(ClosedLineOf(m_targets, m_drop));
		m_openedAt = m_dragged->at;
	}
	// Stops it, or waits on when it went off a moment early.
	SetOpenTimer();
}

std::optional<OpenSpot> ChipEditor::EndDrag() {
	m_ghost.Hide();
	m_dragged.reset();
	const std::optional<OpenSpot> before = m_dragOpen.End();
	SetOpenTimer();
	return before;
}

void ChipEditor::PutBack(const std::optional<OpenSpot>& before) {
	if (before) m_host.OpenAgain(*before);
	else m_lines.Relayout();
}

void ChipEditor::StartGhost(CanvasPane& pane, const CRect& chip, CPoint point, const std::function<void(CDCHandle, const CRect&)>& draw) {
	m_ghostOffset = CPoint(point.x - chip.left, point.y - chip.top);
	const CPoint screen = ScreenOf(pane, point);
	m_ghost.Show(::GetAncestor(pane, GA_ROOT), chip.Size(), CPoint(screen.x - m_ghostOffset.x, screen.y - m_ghostOffset.y), draw);
}
