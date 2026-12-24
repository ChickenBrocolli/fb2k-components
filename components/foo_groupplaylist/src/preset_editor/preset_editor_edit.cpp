#include "stdafx.h"

#include "preset_editor/preset_editor_edit.h"
#include "preset_editor/preset_editor_edit_parts.h"
#include "text/pattern_chips.h"
#include "language/ui_language.h"
#include "controls/popup_parts.h"
#include "controls/ui_spacing.h"
#include "view/header_line.h"

// The edit pane's windows, and the Visual view: the section picker of the three parts and the picked part's lines, one
// open. The open line's boxes are in preset_editor_edit_boxes.cpp, the mouse and the buttons in
// preset_editor_edit_mouse.cpp, the edit boxes and the changes to the lines in preset_editor_edit_changes.cpp, the field
// buttons in preset_editor_palette.cpp.

using namespace edit_parts;

namespace {

// Which lines a part lists: the cover lists its text lines, and its unit stands above the list; a right end is in its
// line's row.
bool ListedInPart(const EditorState& state, size_t line) {
	const PresetLineKind kind = state.lines[line].kind;
	if (PartOfKind(kind) != state.part) return false;
	return kind != PresetLineKind::CoverKey && !IsRightEnd(kind);
}

// "Image + 2 lines", "2 lines", "Image", or hidden: what the cover's ticks show.
std::string CoverSummary(const EditorState& state) {
	const size_t shown = ShownInfoLines(state.lines);
	std::string summary = state.imageShown ? std::string(Tr("Image")) : std::string();
	if (shown > 0) summary += (summary.empty() ? "" : " + ") + LineCountText(shown);
	return summary.empty() ? std::string(Tr("Hidden")) : summary;
}

size_t LineOfKind(const EditorState& state, PresetLineKind kind) {
	for (size_t index = 0; index < state.lines.size(); ++index) {
		if (state.lines[index].kind == kind) return index;
	}
	return SIZE_MAX;
}

// What a line shows, in a row: each field in a small pale box, the text written before or after it muted between,
// so "Codec [Codec]" reads as a word and a field.
void DrawDescription(CDCHandle dc, const UiFonts& fonts, const UiPalette& palette, bool hidden, const std::vector<std::pair<std::wstring, bool>>& parts, const CRect& place) {
	const int pad = fonts.Px(5);
	const int gap = fonts.Px(3);
	const int boxHeight = fonts.lineHeight + fonts.Px(2);
	const int boxTop = place.top + (place.Height() - boxHeight) / 2;
	int x = place.left;
	for (const auto& [piece, faint] : parts) {
		if (x >= place.right) break;
		const int width = TextWidth(dc, fonts.normal, piece);
		if (faint) {
			DrawTextIn(dc, fonts.normal, palette.muted, piece, CRect(x, place.top, (std::min)(x + width, static_cast<int>(place.right)), place.bottom), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
			x += width;
			continue;
		}
		if (x > place.left) x += gap;
		const CRect box(x, boxTop, (std::min)(x + width + 2 * pad, static_cast<int>(place.right)), boxTop + boxHeight);
		FillRoundRect(dc, box, fonts.Px(spacing::kSmallRadius), palette.fieldChip, palette.fieldChip);
		DrawTextIn(dc, fonts.normal, hidden ? palette.muted : palette.text, piece, CRect(box.left + pad, box.top, box.right - pad, box.bottom), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
		x = box.right + gap;
	}
}

// The width DrawDescription draws the parts in, from the left of the first to the right of the last.
int DescriptionWidth(CDCHandle dc, const UiFonts& fonts, const std::vector<std::pair<std::wstring, bool>>& parts) {
	const int pad = fonts.Px(5);
	const int gap = fonts.Px(3);
	int x = 0;
	int drawn = 0;
	for (const auto& [piece, faint] : parts) {
		const int width = TextWidth(dc, fonts.normal, piece);
		if (faint) {
			x += width;
			drawn = x;
			continue;
		}
		if (x > 0) x += gap;
		drawn = x + width + 2 * pad;
		x = drawn + gap;
	}
	return drawn;
}

std::vector<std::pair<std::wstring, bool>> WideParts(const std::string& pattern) {
	std::vector<std::pair<std::wstring, bool>> parts;
	for (const auto& [piece, faint] : LineDescriptionParts(pattern)) parts.push_back({ Wide(piece), faint });
	return parts;
}

// Which view the pane opens in: the one picked last.
cfg_bool cfg_presetEditorCodeView(GUID{ 0xc948cfa4, 0xef8f, 0x44aa, { 0x99, 0x06, 0x6b, 0x18, 0x44, 0x2b, 0x83, 0xba } }, false);

} // namespace

void PresetEditPane::Create(HWND parent, EditorHost* host, bool popup) {
	m_host = host;
	m_popup = popup;
	m_pane.Create(parent, this, !popup);
	if (!popup) {
		m_parts.Create(parent, this, false);
		m_palette.Create(parent, this, false);
	}
	CRect none;
	m_code.Create(m_pane, none, nullptr, WS_CHILD | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL, 0, 1);
	m_code.SetFont(host->Fonts().code);
	// The editor under "Sort order" has no popup for the text around a field, nor a box per line (the Code view).
	m_chips.Create(parent, { .textPopup = !popup, .groupValues = !popup });
	if (!popup) {
		m_stylePane.Create(parent, this, false);
		m_sizeBox.Create(m_stylePane, none, nullptr, WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL | ES_NUMBER | ES_CENTER, 0, 5);
		m_sizeBox.SetLimitText(3);
		m_sizeBox.SetFont(host->Fonts().normal);
		CStatic link;
		link.Create(m_pane, none, TrW("Syntax help").c_str(), WS_CHILD | WS_TABSTOP, 0, kSyntaxLinkId);
		AttachSyntaxLink(m_syntaxLink, link, host->DarkHooks());
		// In the editor's font, underlined by the control.
		m_syntaxLink.SetFont(host->Fonts().normal);
	}
	PaletteChanged();
	m_codeView = !popup && cfg_presetEditorCodeView.get();
}

void PresetEditPane::PaletteChanged() {
	for (CanvasPane* pane : { &m_pane, &m_parts, &m_palette, &m_stylePane }) {
		if (pane->m_hWnd) pane->SetTipLook(EditorTipLook(m_host->Fonts(), m_host->Palette()));
	}
	m_chips.PaletteChanged();
}

void PresetEditPane::Relayout() {
	m_pane.Relayout();
	if (ShownOnParent(m_parts)) m_parts.Relayout();
	if (ShownOnParent(m_palette)) m_palette.Relayout();
	m_chips.RelayoutPopup();
	if (StylePopupOpen()) m_stylePane.Relayout();
}

void PresetEditPane::Place(const CRect& place) {
	m_place = place;
	PlaceDock();
}

CRect PresetEditPane::CardRect() const {
	if (m_place.IsRectEmpty()) return CRect();
	return CRect(m_place.left + ColumnLeft(), m_place.top - 1, m_place.left + ColumnRight(m_place.Width()), m_place.bottom + 1);
}

CRect PresetEditPane::CardOn(const CanvasPane& pane) const {
	CRect window;
	pane.GetWindowRect(window);
	::MapWindowPoints(nullptr, pane.GetParent(), reinterpret_cast<POINT*>(&window), 2);
	CRect card = CardRect();
	card.OffsetRect(-window.left, -window.top);
	return card;
}

COLORREF PresetEditPane::CanvasBackground(CanvasPane& pane) {
	if (&pane == &m_palette) return m_host->Palette().dock;
	return m_host->Palette().box;
}

COLORREF PresetEditPane::CanvasThumbColor(CanvasPane&) {
	return m_host->Palette().faint;
}

void PresetEditPane::CanvasOverlay(CanvasPane& pane, CDCHandle dc) {
	if (&pane == &m_stylePane) return;
	const UiPalette& palette = m_host->Palette();
	if (!m_popup) {
		CRect client;
		pane.GetClientRect(client);
		const CRect card = CardOn(pane);
		// The thin lines that part the section picker, the lines and the field buttons.
		if (&pane == &m_parts) dc.FillSolidRect(CRect(card.left + 1, client.bottom - 1, card.right - 1, client.bottom), palette.border);
		if (&pane == &m_palette) dc.FillSolidRect(CRect(card.left + 1, client.top, card.right - 1, client.top + 1), palette.border);
	}
	DrawFloatingShadows(*m_host, pane, dc);
}

// From the last row or button bottom in view, one pixel lower for the line between rows, to the bottom edge.
CRect PresetEditPane::HiddenPart() const {
	if (m_popup || m_codeView || m_partBox.IsRectEmpty() || m_pane.ContentHeight() <= m_pane.ClientHeight()) return CRect();
	const int top = m_pane.ScrollTop();
	const int bottom = top + m_pane.ClientHeight();
	if (bottom >= m_partBox.bottom) return CRect();
	int last = INT_MIN;
	for (const int stop : m_stopBottoms) {
		if (stop <= bottom && stop > last) last = stop;
	}
	if (last == INT_MIN || last <= top || last >= bottom - 1) return CRect();
	return CRect(m_partBox.left + 1, last + 1, m_partBox.right - 1, bottom);
}

// The panes of the edit card lie on it; the popups and the editor under "Sort order" float.
bool PresetEditPane::CanvasShape(CanvasPane& pane, CRgn& inside) {
	if (m_popup || &pane == &m_stylePane) return false;
	CRgn shape;
	CardShape(m_host->Fonts(), CardOn(pane), shape, inside);
	return true;
}

CRect PresetEditPane::CanvasHidden(CanvasPane& pane) {
	return &pane == &m_pane ? HiddenPart() : CRect();
}

// A scroll of the lines rests with a row's top at the top edge, or at the very end.
int PresetEditPane::CanvasSnap(CanvasPane& pane, int top, int direction) {
	if (&pane != &m_pane || m_popup || m_stopTops.empty()) return top;
	const int end = (std::max)(0, pane.ContentHeight() - pane.ClientHeight());
	if (top <= 0) return 0;
	if (top >= end) return end;
	int below = end;
	int above = 0;
	for (const int stop : m_stopTops) {
		if (stop >= top && stop < below) below = stop;
		if (stop <= top && stop > above) above = stop;
	}
	if (direction > 0) return below;
	if (direction < 0) return above;
	return top - above <= below - top ? above : below;
}

HBRUSH PresetEditPane::CanvasChildColors(CanvasPane&, HDC dc, HWND child) {
	const UiPalette& palette = m_host->Palette();
	std::optional<size_t> line = LineOfEdit(child);
	if (!line) line = LineOfNameEdit(child);
	if (line && *line < m_lineEditOff.size() && m_lineEditOff[*line]) {
		const COLORREF fill = palette.offFill;
		if (m_offBrushColor != fill) {
			if (!m_offBrush.IsNull()) m_offBrush.DeleteObject();
			m_offBrush.CreateSolidBrush(fill);
			m_offBrushColor = fill;
		}
		SetTextColor(dc, palette.offText);
		SetBkColor(dc, fill);
		return m_offBrush;
	}
	return m_chips.EditColors(dc);
}

int PresetEditPane::ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) {
	if (&pane == &m_palette) return ComposeDock(scene, dc, width);
	if (&pane == &m_parts) return ComposeParts(scene, dc, width);
	if (&pane == &m_stylePane) return ComposeStylePopup(scene, dc, width);
	const EditorState& state = m_host->State();
	const UiFonts& fonts = m_host->Fonts();
	m_codePlace = m_syntaxLinkPlace = m_partBox = m_imageRowPlace = m_styleButtonPlace = CRect();
	m_chips.BeginLayout();
	m_rowPlaces.clear();
	m_stopTops.clear();
	m_stopBottoms.clear();
	m_lineEditPlaces.assign(state.lines.size(), CRect());
	m_lineEditOff.assign(state.lines.size(), false);
	m_nameEditPlaces.assign(state.lines.size(), CRect());
	if (m_popup) return ComposePopup(scene, dc, width);
	const int y = m_codeView ? ComposeCode(scene, dc, width, 0) : ComposeVisual(scene, dc, width, 0);
	DrawRowDrop(scene, ColumnLeft() + fonts.Px(spacing::kPanelInset), ColumnRight(width) - fonts.Px(spacing::kPanelInset));
	return y;
}

int PresetEditPane::ColumnLeft() const {
	return m_host->Fonts().Px(spacing::kPaneGap) - CanvasPane::kBarInset;
}

int PresetEditPane::ColumnRight(int width) const {
	return width - m_host->Fonts().Px(spacing::kWindowMargin);
}

int PresetEditPane::PartsHeight() const {
	const UiFonts& fonts = m_host->Fonts();
	const int item = (std::max)(fonts.Px(spacing::kPickerItemHeight), 2 * fonts.Px(spacing::kPickerItemPad) + 2 * fonts.lineHeight);
	return 2 * fonts.Px(spacing::kCardPadding) + item + 1;
}

// The thin line under the section picker is CanvasOverlay's.
int PresetEditPane::ComposeParts(Scene& scene, CDCHandle, int width) {
	const EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	const int left = ColumnLeft() + fonts.Px(spacing::kPanelInset);
	const int right = ColumnRight(width) - fonts.Px(spacing::kPanelInset);
	const int height = PartsHeight();
	const int top = fonts.Px(spacing::kCardPadding);
	const int bottom = height - 1 - fonts.Px(spacing::kCardPadding);
	const int gap = fonts.Px(spacing::kPickerItemGap);
	const int pad = fonts.Px(spacing::kPickerItemPad);
	const int itemWidth = (right - left - 2 * gap) / 3;
	for (int part = 0; part < 3; ++part) {
		const EditorPart shown = static_cast<EditorPart>(part);
		const COLORREF color = PartColor(palette, shown);
		const bool selected = state.part == shown;
		const int itemLeft = left + part * (itemWidth + gap);
		const CRect place(itemLeft, top, part == 2 ? right : itemLeft + itemWidth, bottom);
		const std::string summary = shown == EditorPart::Header ? LineCountText(CountOfKind(state.lines, PresetLineKind::Header))
		                          : shown == EditorPart::Label ? LineCountText(CountOfKind(state.lines, PresetLineKind::Label))
		                                                       : CoverSummary(state);
		const std::wstring title = TrW(shown == EditorPart::Header ? "Header" : shown == EditorPart::Cover ? "Cover" : "Labels row"); // ui-text
		const std::wstring summaryText = Wide(summary);
		const bool hot = !selected && m_parts.IsHot(kCard, static_cast<size_t>(part));
		scene.Draw([=, &fonts, &palette](CDCHandle target) {
			if (selected || hot) {
				const COLORREF fill = selected ? palette.Tint(color) : palette.buttonHot;
				FillRoundRect(target, place, fonts.Px(spacing::kSmallRadius), fill, fill);
			}
			const CRect bar(place.left + pad, place.top + pad, place.left + pad + fonts.Px(spacing::kStripeWidth), place.bottom - pad);
			target.FillSolidRect(bar, color);
			const CRect text(bar.right + pad, place.top + pad, place.right - pad, place.bottom - pad);
			DrawTextIn(target, fonts.bold, color, title, text, DT_SINGLELINE | DT_TOP | DT_END_ELLIPSIS);
			DrawTextIn(target, fonts.caption, palette.muted, summaryText, text, DT_SINGLELINE | DT_BOTTOM | DT_END_ELLIPSIS);
		});
		scene.Hit(place, kCard, static_cast<size_t>(part));
	}
	return height;
}

// The lines of the open part, on the card under the section picker.
int PresetEditPane::ComposeVisual(Scene& scene, CDCHandle dc, int width, int top) {
	EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	CanvasPane& pane = m_pane;
	const int columnLeft = ColumnLeft();
	const int columnRight = ColumnRight(width);
	int y = top;
	m_stopTops.push_back(top);

	const int left = columnLeft + fonts.Px(spacing::kPanelInset);
	const int right = columnRight - fonts.Px(spacing::kPanelInset);
	Scene inside;
	Scene rows;
	y += fonts.Px(spacing::kPanelInset);
	if (state.part == EditorPart::Cover) {
		y = ComposeRule(inside, rows, dc, left, right, y, LineOfKind(state, PresetLineKind::CoverKey), TrW("One cover per"), palette.cover,
		                TrW("Click to change. Tracks with the same value share one cover."));
	}

	// The cover lists its picture first.
	const int listTop = y;
	bool anyRow = false;
	const auto divider = [&](int at) {
		if (anyRow) rows.Draw([=, &palette](CDCHandle target) { target.FillSolidRect(CRect(left + 1, at, right - 1, at + 1), palette.border); });
		anyRow = true;
	};
	if (state.part == EditorPart::Cover) {
		divider(y);
		const CRect row(left, y, right, y + fonts.Px(spacing::kRowHeight));
		const CRect square = TickSquare(fonts, left + fonts.Px(spacing::kTickLeft), row);
		const bool on = state.imageShown;
		const bool hot = pane.IsHot(kImageShown);
		const std::wstring name = TrW("Image");
		const COLORREF color = palette.cover;
		// Selected, the row looks as an open line does, with nothing to edit.
		const bool picked = state.imageRowPicked;
		const bool rowHot = !picked && pane.IsHot(kImageRow);
		inside.Draw([=, &fonts, &palette](CDCHandle target) {
			if (picked) {
				target.FillSolidRect(CRect(row.left + 1, row.top + 1, row.right - 1, row.bottom), palette.Tint(color));
				target.FillSolidRect(CRect(row.left + 1, row.top + 1, row.left + 1 + fonts.Px(spacing::kStripeWidth), row.bottom), color);
			} else if (rowHot) {
				target.FillSolidRect(CRect(row.left + 1, row.top + 1, row.right - 1, row.bottom), palette.buttonHot);
			}
		});
		rows.Hit(row, kImageRow);
		m_imageRowPlace = row;
		rows.Draw([=, &fonts, &palette](CDCHandle target) {
			DrawTick(target, palette, fonts, square, on, hot);
			DrawTextIn(target, fonts.normal, palette.text, name, CRect(square.right + fonts.Px(10), row.top, row.right, row.bottom), DT_SINGLELINE | DT_VCENTER);
		});
		CRect target = square;
		target.InflateRect(fonts.Px(spacing::kTickHitMargin), fonts.Px(spacing::kTickHitMargin));
		rows.Hit(target, kImageShown, 0, 0, true, ImageTickTip());
		m_stopTops.push_back(row.top);
		m_stopBottoms.push_back(row.bottom);
		y = row.bottom;
	}
	for (size_t index = 0; index < state.lines.size(); ++index) {
		if (!ListedInPart(state, index)) continue;
		divider(y);
		y = ComposeRow(inside, rows, dc, index, left, right, y);
	}
	if (anyRow) {
		const CRect list(left, listTop, right, y);
		Scene frame;
		frame.Draw([=, &fonts, &palette](CDCHandle target) { FillRoundRect(target, list, fonts.Px(spacing::kRadius), palette.box, palette.border); });
		frame.Append(inside);
		inside = std::move(frame);
		inside.Append(rows);
		y += fonts.Px(spacing::kBlockGap);
	} else {
		inside.Append(rows);
		// A part with no lines says in one dim sentence what its lines do, where they would stand.
		const std::wstring hint = TrW(state.part == EditorPart::Header ? "Tracks with the same values make one group" : "Small rows between the tracks, such as Disc 2"); // ui-text
		const CRect place(left + fonts.Px(4), y, right, y + fonts.Px(32));
		inside.Draw([=, &fonts, &palette](CDCHandle target) { DrawTextIn(target, fonts.normal, palette.muted, hint, place, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS); });
		m_stopBottoms.push_back(place.bottom);
		y = place.bottom + fonts.Px(6);
	}

	{
		const CRect place(left, y, right, y + fonts.Px(spacing::kAddRowHeight));
		const bool hot = pane.IsHot(kAddLine);
		const bool pressed = pane.IsPressed(kAddLine);
		const COLORREF partColor = PartColor(palette, state.part);
		inside.Draw([=, &fonts, &palette](CDCHandle target) { DrawAddLineButton(target, palette, fonts, place, partColor, hot, pressed); });
		inside.Hit(place, kAddLine);
		m_stopTops.push_back(place.top);
		m_stopBottoms.push_back(place.bottom);
		y += place.Height();
	}
	if (state.part == EditorPart::Label) {
		m_stopTops.push_back(y + fonts.Px(spacing::kBlockGap));
		y = ComposeHideUniform(inside, dc, left, left + fonts.Px(spacing::kTickSize + spacing::kSettingTextGap), right, y + fonts.Px(spacing::kBlockGap));
		m_stopBottoms.push_back(y);
	}
	y += fonts.Px(spacing::kPanelInset);
	m_partBox = CRect(columnLeft, top, columnRight, y);
	m_stopBottoms.push_back(y);
	scene.Append(inside);
	return y;
}

// The tick at left, its name from textLeft, level with the name's first line.
int PresetEditPane::ComposeHideUniform(Scene& scene, CDCHandle dc, int left, int textLeft, int right, int top) {
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	const std::wstring text = TrW("Hide a label that is the same for the whole group, such as Disc 1");
	const bool on = m_host->State().preset.hideUniformLabels;
	const int firstLine = fonts.Px(spacing::kSettingRowHeight);
	const CRect square = TickSquare(fonts, left, CRect(left, top, right, top + firstLine));
	const int textTop = top + (firstLine - fonts.lineHeight) / 2;
	const int textHeight = WrappedTextHeight(dc, fonts.normal, text, right - textLeft);
	const CRect place(left, top, right, (std::max)(top + firstLine, textTop + textHeight + (firstLine - fonts.lineHeight) / 2));
	scene.Draw([=, &fonts, &palette](CDCHandle target) {
		DrawTick(target, palette, fonts, square, on, false);
		DrawTextIn(target, fonts.normal, palette.text, text, CRect(textLeft, textTop, place.right, place.bottom), DT_WORDBREAK);
	});
	scene.Hit(place, kHideUniform);
	return place.bottom;
}

// The pane as the small editor under "Sort order" (SortBar): the open line's chips and the field buttons, in a frame.
int PresetEditPane::ComposePopup(Scene& scene, CDCHandle dc, int width) {
	const EditorState& state = m_host->State();
	const UiFonts& fonts = m_host->Fonts();
	if (state.line >= state.lines.size()) return 0;
	const int pad = fonts.Px(spacing::kPopupPadding);
	int y = ComposeOpenLine(scene, dc, pad, pad, width - pad, state.line, CRect());
	y = ComposePalette(scene, dc, pad, y + fonts.Px(4), width - pad);
	const int bottom = y + pad - fonts.Px(6);
	DrawPopupEdge(scene, m_host->Palette(), width, bottom);
	return bottom;
}

// A line shown above the list, as a sentence with one chip: "One cover per [Album ▾]". The chip opens the line's boxes
// below it, marked in color.
int PresetEditPane::ComposeRule(Scene& inside, Scene& rows, CDCHandle dc, int left, int right, int top, size_t keyLine, const std::wstring& before,
                                COLORREF color, const std::wstring& tip) {
	EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	if (keyLine >= state.lines.size()) return top;
	const bool open = state.line == keyLine;
	const std::wstring unit = Wide(LineDescription(state.lines[keyLine].pattern));
	const int height = fonts.Px(32);
	const int beforeWidth = TextWidth(dc, fonts.normal, before) + fonts.Px(8);
	// The triangle at the chip's right end says a press opens it.
	const int arrowWidth = fonts.Px(spacing::kDropChipArrowWidth);
	const int chipWidth = TextWidth(dc, fonts.normal, unit) + fonts.Px(spacing::kDropChipPadding) + arrowWidth;
	const int chipHeight = UiChipHeight(fonts);
	const CRect chip(left + beforeWidth, top + (height - chipHeight) / 2, left + beforeWidth + chipWidth, top + (height + chipHeight) / 2);
	const bool hot = m_pane.IsHot(kRuleChip, keyLine);
	// Closed, the rule takes a chip dropped on its own, after the fields it names.
	const bool dropsOn = !open && m_chips.DropsOn(keyLine);
	if (!open) m_chips.AddTarget({ keyLine, TakesBar(state.lines[keyLine].kind), state.LineInCode(keyLine), RectOf(chip), ChipsOfPattern(state.lines[keyLine].pattern).size(), {}, true });
	inside.Draw([=, &fonts, &palette](CDCHandle target) {
		DrawTextIn(target, fonts.normal, palette.muted, before, CRect(left, top, chip.left, top + height), DT_SINGLELINE | DT_VCENTER);
		const COLORREF fill = palette.fieldChip;
		const COLORREF border = dropsOn ? palette.chipSelected : open ? color : palette.fieldChipBorder;
		FillRoundRect(target, chip, fonts.Px(spacing::kRadius), hot ? BlendColor(fill, palette.text, 0.94) : fill, border, false, open ? fonts.Px(spacing::kFocusBorder) : 1);
		const CRect arrow(chip.right - arrowWidth - fonts.Px(spacing::kDropChipArrowInset), chip.top, chip.right - fonts.Px(spacing::kDropChipArrowInset), chip.bottom);
		DrawTextIn(target, fonts.normal, palette.text, unit, CRect(chip.left + fonts.Px(spacing::kDropChipTextLeft), chip.top, arrow.left, chip.bottom), DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
		DrawDownTriangle(target, arrow, fonts.Px(spacing::kDropChipTriangle), palette.muted);
	});
	if (dropsOn) m_chips.DrawChipDrop(inside, chip.right - arrowWidth - fonts.Px(spacing::kDropChipArrowInset), chip.top + fonts.Px(6), chip.bottom - fonts.Px(6));
	inside.Hit(chip, kRuleChip, keyLine, 0, true, tip);
	m_stopTops.push_back(top);
	m_stopBottoms.push_back(top + height);
	int y = top + height + fonts.Px(8);
	if (open) {
		const int editTop = y;
		y = ComposeOpenLine(rows, dc, left + fonts.Px(14), y + fonts.Px(10), right - fonts.Px(10), keyLine, CRect()) + fonts.Px(2);
		const CRect frame(left, editTop, right, y);
		Scene back;
		back.Draw([=, &fonts, &palette](CDCHandle target) {
			FillRoundRect(target, frame, fonts.Px(spacing::kRadius), palette.box, palette.border);
			target.FillSolidRect(CRect(frame.left + 1, frame.top + 1, frame.left + 1 + fonts.Px(spacing::kStripeWidth), frame.bottom - 1), color);
		});
		back.Append(rows);
		rows = std::move(back);
		m_rowPlaces.push_back({ keyLine, frame });
		m_stopBottoms.push_back(frame.bottom);
		y += fonts.Px(spacing::kBlockGap);
	}
	return y;
}

// A row of the picked part's list: grip, tick and name box (a cover text line's), what the line shows, and ×. A closed
// header or label row shows its line, a faint rule and its right end, sharing the row as the panel shares it
// (SplitHeaderLine). The open row has its boxes (ComposeOpenLine) in place of what it shows.
int PresetEditPane::ComposeRow(Scene& inside, Scene& rows, CDCHandle dc, size_t index, int left, int right, int top) {
	EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	CanvasPane& pane = m_pane;
	const PresetLine& line = state.lines[index];
	const COLORREF partColor = PartColor(palette, state.part);
	const bool open = RowOfLine(state.lines, state.line) == index;
	const bool info = line.kind == PresetLineKind::CoverText;
	// Open, the controls stand in a band as tall as the chip box's first row, which starts a little below the row's top.
	const int rowHeight = open ? fonts.Px(48) : fonts.Px(spacing::kRowHeight);
	const CRect place(left, top, right, top + rowHeight);
	rows.Hit(place, kRow, index);

	if (CountOfKind(state.lines, line.kind) > 1) {
		const CRect grip(left + fonts.Px(4), place.top, left + fonts.Px(18), place.bottom);
		const bool hot = pane.IsHot(kRowGrip, index);
		rows.Draw([=, &fonts, &palette](CDCHandle target) { DrawGrip(target, palette, fonts, grip, hot); });
		rows.Hit(grip, kRowGrip, index);
	}
	int textLeft = left + fonts.Px(26);
	if (info) {
		const CRect square = TickSquare(fonts, left + fonts.Px(spacing::kTickLeft), place);
		const bool on = line.shown;
		const bool hot = pane.IsHot(kRowShown, index);
		rows.Draw([=, &fonts, &palette](CDCHandle target) { DrawTick(target, palette, fonts, square, on, hot); });
		CRect target = square;
		target.InflateRect(fonts.Px(spacing::kTickHitMargin), fonts.Px(spacing::kTickHitMargin));
		rows.Hit(target, kRowShown, index, 0, true, InfoTickTip());
		textLeft = square.right + fonts.Px(12);
		const int height = fonts.Px(24);
		const CRect frame(textLeft, place.top + (rowHeight - height) / 2, textLeft + fonts.Px(spacing::kLineNameWidth), place.top + (rowHeight + height) / 2);
		ComposeNameBox(rows, index, frame, partColor);
		textLeft = frame.right + fonts.Px(12);
	}
	int controlsLeft = right - fonts.Px(8);
	CRect removeButton;
	if (CanRemoveLine(state.lines, index)) {
		const int size = fonts.Px(spacing::kRemoveButtonWidth);
		removeButton = CRect(controlsLeft - size, place.top + (rowHeight - fonts.Px(24)) / 2, controlsLeft, place.top + (rowHeight + fonts.Px(24)) / 2);
		const bool hot = pane.IsHot(kRowRemove, index);
		const bool pressed = pane.IsPressed(kRowRemove, index);
		const CRect button = removeButton;
		rows.Draw([=, &fonts, &palette](CDCHandle target) { DrawRemoveButton(target, palette, fonts, button, hot, pressed); });
		rows.Hit(button, kRowRemove, index);
		controlsLeft = button.left - fonts.Px(4);
	}
	const bool hot = pane.IsHot(kRow, index);
	int y = place.bottom;
	if (open) {
		y = (std::max)(y, ComposeOpenLine(rows, dc, textLeft - fonts.Px(4), place.top + fonts.Px(4), controlsLeft, index, removeButton) + fonts.Px(4));
		const int openBottom = y;
		inside.Draw([=, &fonts, &palette](CDCHandle target) {
			target.FillSolidRect(CRect(place.left + 1, place.top + 1, place.right - 1, openBottom), palette.Tint(partColor));
			target.FillSolidRect(CRect(left + 1, place.top + 1, left + 1 + fonts.Px(spacing::kStripeWidth), openBottom), partColor);
		});
	} else {
		const std::vector<std::pair<std::wstring, bool>> description = WideParts(line.pattern);
		const bool hidden = info && !line.shown;
		// A header or label line is ruled to its right end, as in the panel; a cover text line is not.
		const bool ruled = line.kind == PresetLineKind::Header || line.kind == PresetLineKind::Label;
		const size_t end = RightEndOf(state.lines, index);
		const bool endShown = end != SIZE_MAX && state.lines[end].shown && !state.lines[end].pattern.empty() && !RightEndHasNoLine(state.lines, end);
		const std::vector<std::pair<std::wstring, bool>> endParts = endShown ? WideParts(state.lines[end].pattern) : std::vector<std::pair<std::wstring, bool>>();
		const int textWidth = DescriptionWidth(dc, fonts, description);
		const int ruleGap = fonts.Px(8);
		const HeaderLineSpans spans = SplitHeaderLine({ textLeft, controlsLeft }, controlsLeft,
			{ textWidth, endShown ? DescriptionWidth(dc, fonts, endParts) : 0, TextWidth(dc, fonts.normal, kShortestRightEnd) }, 0, 2 * ruleGap);
		const bool endFits = spans.summary.right > spans.summary.left;
		const int ruleLeft = (std::min)(textLeft + textWidth, spans.text.right) + ruleGap;
		const int ruleRight = (endFits ? spans.summary.left : controlsLeft) - ruleGap;
		const COLORREF ruleColor = BlendColor(partColor, palette.box, 0.4);
		inside.Draw([=, &fonts, &palette](CDCHandle target) {
			if (hot) target.FillSolidRect(CRect(place.left + 1, place.top + 1, place.right - 1, place.bottom), palette.buttonHot);
			DrawDescription(target, fonts, palette, hidden, description, CRect(textLeft, place.top, spans.text.right, place.bottom));
			if (ruled && ruleRight > ruleLeft) target.FillSolidRect(CRect(ruleLeft, place.CenterPoint().y, ruleRight, place.CenterPoint().y + 1), ruleColor);
			if (endFits) DrawDescription(target, fonts, palette, false, endParts, CRect(spans.summary.left, place.top, spans.summary.right, place.bottom));
		});
		// A chip dropped anywhere on the row goes in after what the line shows.
		const size_t chipCount = ChipsOfPattern(line.pattern).size();
		m_chips.AddTarget({ index, TakesBar(line.kind), state.LineInCode(index), RectOf(place), chipCount, {}, true });
		if (m_chips.DropsOn(index)) {
			rows.Draw([=, &palette](CDCHandle target) {
				CBrush edge;
				edge.CreateSolidBrush(palette.chipSelected);
				target.FrameRect(CRect(place.left + 1, place.top + 1, place.right - 1, place.bottom), edge);
			});
			const int chipHeight = fonts.lineHeight + fonts.Px(2);
			const int chipTop = place.top + (place.Height() - chipHeight) / 2;
			m_chips.DrawChipDrop(rows, chipCount == 0 ? textLeft - fonts.Px(4) : (std::min)(textLeft + textWidth, spans.text.right) + fonts.Px(2), chipTop, chipTop + chipHeight);
		}
	}
	m_rowPlaces.push_back({ index, CRect(left, place.top, right, y) });
	m_stopTops.push_back(place.top);
	m_stopBottoms.push_back(place.bottom);
	m_stopBottoms.push_back(y);
	return y;
}

// While a row is dragged by its grip: a line where it would go, in its part's colour.
void PresetEditPane::DrawRowDrop(Scene& scene, int left, int right) {
	const EditorState& state = m_host->State();
	if (!m_rowDragging || !m_rowDrop || !m_pressedRow || *m_pressedRow >= state.lines.size()) return;
	const PresetLineKind kind = state.lines[*m_pressedRow].kind;
	std::optional<int> at;
	int lastBottom = 0;
	int rowLeft = left;
	int rowRight = right;
	for (const auto& [index, place] : m_rowPlaces) {
		if (index >= state.lines.size() || state.lines[index].kind != kind) continue;
		rowLeft = place.left;
		rowRight = place.right;
		if (index == m_rowDrop) at = place.top;
		lastBottom = place.bottom;
	}
	const int y = at ? *at : lastBottom;
	const UiFonts& fonts = m_host->Fonts();
	const COLORREF color = PartColor(m_host->Palette(), PartOfKind(kind));
	const CRect drop(rowLeft, y - fonts.Px(1), rowRight, y + fonts.Px(1));
	scene.Draw([=](CDCHandle target) { target.FillSolidRect(drop, color); });
}

void PresetEditPane::SetCodeView(bool code) {
	if (code == m_codeView) return;
	CloseChipPopup(true);
	m_codeView = code;
	cfg_presetEditorCodeView = code;
	EditorState& state = m_host->State();
	if (code) {
		// The Code view selects a line by the cursor in its box; the Image row has none.
		state.imageRowPicked = false;
		m_seenOpenLine = state.line;
		m_focusedLine = state.line;
		m_focusOpenLine = true;
	} else {
		// The open line in the Visual view is the one the cursor was in.
		m_pane.SetFocus();
		state.chip.reset();
		state.code = LinesInCode(state.lines, state.code);
	}
	m_pane.ScrollTo(0);
	PlaceDock();
	m_host->SelectionChanged();
}
