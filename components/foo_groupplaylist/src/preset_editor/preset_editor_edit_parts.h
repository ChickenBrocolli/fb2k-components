#pragma once

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

#include "controls/canvas_pane.h"
#include "controls/ui_kit.h"
#include "language/ui_language.h"
#include "preset_editor/chip_parts.h"
#include "preset_editor/pattern_tools.h"
#include "preset_editor/preset_editor_internal.h"
#include "groups/group_keys.h"
#include "text/pattern_check.h"
#include "controls/ui_spacing.h"

// The parts the preset editor's panes are made of: the edit pane's actions, field buttons, ticks and tooltips, shared by
// its Visual and Code views; and the cards, tabs and shadows, which the window and its other panes use too. What a chip
// looks like is in chip_parts.h.
namespace edit_parts {

using namespace chip_parts;

enum Action {
	kCard = 1,
	kRow,
	kRowGrip,
	kRowShown,
	kImageShown,
	kImageRow,
	kRowRemove,
	kLineMode,
	kLineLists,
	kCodeAddLine,
	kInsertField,
	kRuleChip,
	kAddLine,
	kHideUniform,
	// The open header line's size and bold: the button that opens their popup, and the popup's choices (a: the size).
	kLineStyle,
	kStyleSize,
	kStyleBold,
};

constexpr int kSyntaxLinkId = 5;
constexpr int kFirstLineEditId = 1000;
// After the ids of the line boxes, however many lines there are.
constexpr int kFirstNameEditId = 30000;

struct FieldGroup {
	// The English name, translated where it is shown.
	const char* name;
	std::vector<const char*> fields;
	// Also among the buttons of the editor under "Sort order".
	bool inSortOrder = true;
};

inline const char* const kGroupNames[] = { "Album info", "Quality", "Per track", "Whole group" }; // ui-text

// Fields whose value differs per track: the "Per track" buttons, and the fields that split at every track (SplitsPerTrack).
inline constexpr const char* kPerTrackFields[] = { "tracknumber", "title", "length" };

// The field buttons. Their names come from the field menu (ShortFieldName).
inline const std::vector<FieldGroup>& FieldGroups() {
	static const std::vector<FieldGroup> groups = {
		{ kGroupNames[0], { "album artist", "artist", "composer", "album", "date", "genre", "discnumber" } },
		{ kGroupNames[1], { "codec", "samplerate", "bitrate" } },
		{ kGroupNames[2], { std::begin(kPerTrackFields), std::end(kPerTrackFields) } },
		{ kGroupNames[3], { "gp_tracks", "gp_length", "gp_bitrate", "gp_size", "gp_playcount" }, false },
	};
	return groups;
}

// The file path, the default sort order, as a button of the editor under "Sort order" only.
inline constexpr const char* kFilePathField = "path_sort";

inline constexpr const char* kSeparators[] = { " - ", " \xC2\xB7 ", " \xE2\x80\xA2 ", " | ", " / ", ", ", " " };

// "3 lines" or "3줄".
inline std::string LineCountText(size_t count) {
	return CountText(count, "line", "lines", "\xEC\xA4\x84");
}

// The grip a row is dragged by: six dots, two across and three down, faint until the mouse is on it.
inline void DrawGrip(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& place, bool hot) {
	const COLORREF dot = hot ? BlendColor(palette.text, palette.box, 0.8) : palette.faint;
	const int size = (std::max)(fonts.Px(2), 1);
	const int left = place.left + (place.Width() - fonts.Px(3) - size) / 2;
	const int top = place.top + (place.Height() - fonts.Px(8) - size) / 2;
	for (int column = 0; column < 2; ++column) {
		for (int row = 0; row < 3; ++row) dc.FillSolidRect(CRect(left + column * fonts.Px(3), top + row * fonts.Px(4), left + column * fonts.Px(3) + size, top + row * fonts.Px(4) + size), dot);
	}
}

// disabled: a tick that cannot be pressed, greyed with its mark kept.
inline void DrawTick(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& square, bool on, bool hot, bool disabled = false) {
	if (disabled) {
		FillRoundRect(dc, square, fonts.Px(spacing::kSmallRadius), palette.offFill, palette.border);
		if (on) DrawCheckMark(dc, square, palette.faint, fonts.Px(2));
		return;
	}
	FillRoundRect(dc, square, fonts.Px(spacing::kSmallRadius), on ? palette.accent : hot ? palette.buttonHot : palette.box, on ? palette.accent : palette.tickBorder);
	if (on) DrawCheckMark(dc, square, palette.box, fonts.Px(2));
}

inline CRect TickSquare(const UiFonts& fonts, int left, const CRect& row) {
	const int size = fonts.Px(spacing::kTickSize);
	return CRect(left, row.top + (row.Height() - size) / 2, left + size, row.top + (row.Height() + size) / 2);
}

// The button that adds a line, in both views: an empty slot with a dashed edge and a plus in the middle, in the part's
// colour under the mouse.
inline void DrawAddLineButton(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& place, COLORREF partColor, bool hot, bool pressed = false) {
	const COLORREF fill = pressed ? palette.buttonPressed : hot ? palette.Tint(partColor) : palette.box;
	FillRoundRect(dc, place, fonts.Px(spacing::kRadius), fill, hot ? partColor : palette.textChipBorder, true);
	const COLORREF plus = hot ? partColor : palette.text;
	const int arm = fonts.Px(7);
	const int thick = (std::max)(fonts.Px(2), 1);
	const CPoint middle = place.CenterPoint();
	dc.FillSolidRect(CRect(middle.x - arm, middle.y - thick / 2, middle.x + arm, middle.y - thick / 2 + thick), plus);
	dc.FillSolidRect(CRect(middle.x - thick / 2, middle.y - arm, middle.x - thick / 2 + thick, middle.y + arm), plus);
}

// The red words under a pattern with a mistake, short enough for one line; empty for none.
inline std::wstring ProblemText(PatternProblem problem) {
	switch (problem) {
	case PatternProblem::UnpairedPercent: return TrW("A % has no partner");
	case PatternProblem::MissingCloseBracket: return TrW("A closing ] is missing");
	case PatternProblem::MissingOpenBracket: return TrW("An opening [ is missing");
	default: return {};
	}
}

// The red words under a pattern box, wrapped to a second line if they do not fit; gives back the bottom.
inline int ComposeProblem(Scene& scene, CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const std::wstring& problem, int left, int right, int top) {
	const int height = (std::max)(WrappedTextHeight(dc, fonts.caption, problem, right - left), fonts.lineHeight);
	const CRect place(left, top, right, top + height);
	scene.Draw([=, &fonts, &palette](CDCHandle target) { DrawTextIn(target, fonts.caption, palette.danger, problem, place, DT_WORDBREAK); });
	return place.bottom;
}

inline std::wstring InfoTickTip() { return TrW("Show this line beside the cover. Unticked, it does not split covers either."); }
inline std::wstring ImageTickTip() { return TrW("Show the cover picture"); }
inline std::wstring RightEndTickTip(bool noLine = false) { return TrW(noLine ? "The right end shows only beside a line with something in it" : "Show the right end"); } // ui-text
inline std::wstring ListsTip(bool lists) { return TrW(lists ? "Lists every value on one cover" : "A change starts a new cover"); } // ui-text
inline constexpr int kStyleSizes[] = { kSmallHeaderLinePercent, kNormalHeaderLinePercent, kLargeHeaderLinePercent };
inline std::wstring SizeTip(int percent) {
	return TrW(percent == kSmallHeaderLinePercent ? "Small" : percent == kLargeHeaderLinePercent ? "Large" : "Normal size");
}

// The per-track fields split at every track in a line that splits (a header, the cover key, a cover line that does not
// list).
inline bool SplitsPerTrack(const std::string& field, const PresetLine& line) {
	std::string name = field;
	for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	const bool perTrack = std::any_of(std::begin(kPerTrackFields), std::end(kPerTrackFields), [&](const char* perTrackField) { return name == perTrackField; });
	return perTrack && LineSplits(line);
}

// A | breaks a cover text line in two (CoverLinesOfLine), so such a line takes no new separator with one.
inline bool TakesBar(PresetLineKind kind) { return kind != PresetLineKind::CoverText; }

// The button that picks whether an info line splits or lists. Its mark is two boxes apart, as two covers; or one box with
// three bars in it, as one cover listing the values.
inline void DrawListsButton(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& button, bool lists, bool hot, bool pressed = false) {
	DrawUiButton(dc, palette, fonts, button, std::wstring(), UiButtonLook::Normal, hot, true, nullptr, pressed);
	const COLORREF color = palette.text;
	const COLORREF fill = pressed ? palette.buttonPressed : hot ? palette.buttonHot : palette.button;
	const int height = fonts.Px(10);
	const int top = button.top + (button.Height() - height) / 2;
	const int width = fonts.Px(18);
	const int left = button.left + (button.Width() - width) / 2;
	const int radius = fonts.Px(2);
	if (!lists) {
		const int box = (width - fonts.Px(4)) / 2;
		FillRoundRect(dc, CRect(left, top, left + box, top + height), radius, fill, color);
		FillRoundRect(dc, CRect(left + width - box, top, left + width, top + height), radius, fill, color);
		return;
	}
	FillRoundRect(dc, CRect(left, top, left + width, top + height), radius, fill, color);
	const int bar = fonts.Px(3);
	const int barTop = top + height / 2 - (std::max)(fonts.Px(1), 1) / 2;
	const int thick = (std::max)(fonts.Px(1), 1);
	for (int index = 0; index < 3; ++index) {
		const int x = left + fonts.Px(3) + index * (bar + fonts.Px(2));
		dc.FillSolidRect(CRect(x, barTop, x + bar, barTop + thick), color);
	}
}

// A card on the grey: the preview's, and the edit card on the right. Its corners are rounded but the top-left one, where
// its tabs stand on it. shape is all of it; inside is shape without its one-pixel edge. The editor window draws the card
// behind its panes, and the panes on it show their content only in inside (CanvasShape), so the card reads as one piece.
inline void CardShape(const UiFonts& fonts, const CRect& card, CRgn& shape, CRgn& inside) {
	const int radius = fonts.Px(spacing::kPanelRadius);
	// A rounded region leaves out one more column and row on the right and at the bottom than RoundRect fills for the
	// same rectangle, so it is given one more of each.
	shape.CreateRoundRectRgn(card.left, card.top, card.right + 1, card.bottom + 1, 2 * radius, 2 * radius);
	CRgn corner;
	corner.CreateRectRgn(card.left, card.top, card.left + radius, card.top + radius);
	shape.CombineRgn(corner, RGN_OR);
	inside.CreateRectRgn(0, 0, 0, 0);
	inside.CopyRgn(shape);
	for (const CPoint step : { CPoint(1, 0), CPoint(-1, 0), CPoint(0, 1), CPoint(0, -1) }) {
		CRgn moved;
		moved.CreateRectRgn(0, 0, 0, 0);
		moved.CopyRgn(shape);
		moved.OffsetRgn(step);
		inside.CombineRgn(moved, RGN_AND);
	}
}

inline void DrawCard(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& card, COLORREF fill) {
	if (card.IsRectEmpty()) return;
	CRgn shape, inside;
	CardShape(fonts, card, shape, inside);
	CBrush edge, filling;
	edge.CreateSolidBrush(palette.border);
	filling.CreateSolidBrush(fill);
	CRgn rim;
	rim.CreateRectRgn(0, 0, 0, 0);
	rim.CombineRgn(shape, inside, RGN_DIFF);
	dc.FillRgn(rim, edge);
	dc.FillRgn(inside, filling);
}

// A tab over a card: [ blocks Visual | { } Code ], [ Playlist | Samples ].
struct Tab {
	std::wstring text;
	// An icon before the text, or nothing.
	std::wstring mark;
};

inline int TabWidth(CDCHandle dc, const UiFonts& fonts, const Tab& tab) {
	const int markWidth = tab.mark.empty() ? 0 : TextWidth(dc, MarkFont(fonts), tab.mark) + fonts.Px(spacing::kTabMarkGap);
	return 2 * fonts.Px(spacing::kTabPadding) + markWidth + TextWidth(dc, fonts.bold, tab.text);
}

inline Tab ViewTab(const UiFonts& fonts, bool code) {
	return { TrW(code ? "Code" : "Visual"), code ? CodeMark(fonts) : VisualMark(fonts) };
}

// Two tabs side by side, standing on the card whose top edge is the row at places' bottom. The tab in use is joined to the
// card, whose edge is open under it; the other stands behind, a little lower and greyer. The two share one column of
// pixels. The one behind is drawn first, so that column is the edge of the tab in use.
// hot, pressed: the tab the mouse is on, or held down with the mouse on it, or -1.
inline void DrawTabs(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect (&places)[2], const Tab (&tabs)[2], int selected, int hot, int pressed) {
	const int radius = fonts.Px(spacing::kRadius);
	for (const int index : { 1 - selected, selected }) {
		const CRect& place = places[index];
		const bool on = index == selected;
		const int top = on ? place.top : place.top + fonts.Px(spacing::kTabBehindDrop);
		// Rounded on top only: a rounded shape that runs on below the tab, cut at the card's edge.
		const CRect shape(place.left, top, place.right, place.bottom + 1 + 2 * radius);
		const COLORREF fill = on ? palette.box : pressed == index ? palette.buttonPressed : BlendColor(palette.page, palette.box, hot == index ? 0.25 : 0.5);
		const int saved = dc.SaveDC();
		dc.IntersectClipRect(CRect(place.left, top, place.right, on ? place.bottom + 1 : place.bottom));
		FillRoundRect(dc, shape, radius, fill, palette.border);
		dc.RestoreDC(saved);
		if (on) dc.FillSolidRect(CRect(place.left + 1, place.bottom, place.right - 1, place.bottom + 1), palette.box);
		const HFONT textFont = on ? fonts.bold.m_hFont : fonts.normal.m_hFont;
		const COLORREF color = on ? palette.text : palette.muted;
		const std::wstring& mark = tabs[index].mark;
		const std::wstring& text = tabs[index].text;
		const int markWidth = mark.empty() ? 0 : TextWidth(dc, MarkFont(fonts), mark);
		const int markGap = markWidth ? fonts.Px(spacing::kTabMarkGap) : 0;
		const int textWidth = TextWidth(dc, textFont, text);
		const int labelLeft = place.left + (place.Width() - markWidth - markGap - textWidth) / 2;
		int x = labelLeft;
		if (markWidth) {
			DrawTextIn(dc, MarkFont(fonts), color, mark, CRect(x, top, x + markWidth, place.bottom), DT_SINGLELINE | DT_VCENTER);
			x += markWidth + markGap;
		}
		DrawTextIn(dc, textFont, color, text, CRect(x, top, x + textWidth, place.bottom), DT_SINGLELINE | DT_VCENTER);
		if (on) dc.FillSolidRect(CRect(labelLeft, place.bottom - fonts.Px(spacing::kTabUnderline), x + textWidth, place.bottom), palette.accent);
	}
}

// The shadows of the floating windows on a window below them, in its client coordinates; a window does not shade itself.
inline void DrawFloatingShadows(EditorHost& host, HWND below, CDCHandle dc) {
	CRect own;
	::GetWindowRect(below, own);
	for (CRect rect : host.FloatingWindows()) {
		if (rect == own) continue;
		::MapWindowPoints(nullptr, below, reinterpret_cast<POINT*>(&rect), 2);
		DrawShadow(dc, rect, host.Fonts().Px(8), host.Palette().shadowAlpha);
	}
}

} // namespace edit_parts
