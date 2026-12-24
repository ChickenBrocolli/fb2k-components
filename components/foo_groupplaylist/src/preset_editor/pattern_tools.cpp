#include "stdafx.h"

#include "preset_editor/pattern_tools.h"
#include "preset_editor/chip_parts.h"
#include "controls/canvas_pane.h"
#include "controls/list_popup.h"
#include "text/text_painter.h"
#include "text/text_parts.h"
#include "text/field_list.h"
#include "language/ui_language.h"

using namespace field_list;

std::vector<FieldListEntry> FieldList(bool withSyntax, bool withGroupValues) {
	std::vector<FieldListEntry> list;
	for (const FieldGroup& group : kFieldGroups) {
		if ((!withSyntax && group.entries == kSyntaxPieces) || (!withGroupValues && group.entries == kGroupValueFields)) continue;
		for (size_t index = 0; index < group.count; ++index) {
			const FieldEntry& entry = group.entries[index];
			list.push_back({ Tr(group.label), Tr(entry.label), entry.text, Tr(entry.description) });
		}
	}
	return list;
}

std::optional<std::string> ChooseFieldFromList(CanvasPane& pane, CRect button, bool withSyntax, bool withGroupValues, const UiPalette& palette, const UiFonts& fonts) {
	button.OffsetRect(0, -pane.ScrollTop());
	pane.ClientToScreen(button);
	const std::vector<FieldListEntry> fields = FieldList(withSyntax, withGroupValues);
	std::vector<ListPopupRow> rows;
	std::vector<size_t> fieldOfRow;
	std::string group;
	for (size_t index = 0; index < fields.size(); ++index) {
		if (index == 0 || fields[index].group != group) {
			group = fields[index].group;
			rows.push_back({ Wide(group), {}, {} });
			fieldOfRow.push_back(SIZE_MAX);
		}
		rows.push_back({ {}, Wide(fields[index].name), Wide(fields[index].description) });
		fieldOfRow.push_back(index);
	}
	const std::optional<size_t> row = RunListPopup(pane, button, rows, palette, fonts);
	if (!row || *row >= fieldOfRow.size() || fieldOfRow[*row] == SIZE_MAX) return std::nullopt;
	return fields[fieldOfRow[*row]].text;
}

std::string PatternPreviewValue(const char* pattern, bool colorMarks) {
	auto playlists = playlist_manager::get();
	const t_size count = playlists->activeplaylist_get_item_count();
	if (count == 0) return Tr("(the playlist is empty)");
	t_size item = playlists->activeplaylist_get_focus_item();
	if (item >= count) item = 0;

	titleformat_object::ptr script;
	if (!titleformat_compiler::get()->compile(script, colorMarks ? WithColorMarks(pattern).c_str() : pattern)) return Tr("(the pattern has a syntax error)");
	pfc::string8 value;
	playlists->activeplaylist_item_format_title(item, nullptr, value, script, nullptr, playback_control::display_level_all);
	if (value.is_empty()) return Tr("(empty for the focused track)");
	return WithoutColorMarks(value.c_str());
}

std::string DescribePatternPreview(const char* pattern) {
	return std::string(Tr("Preview:")) + '\t' + PatternPreviewValue(pattern);
}

void DrawPreviewText(HWND dialog, const DRAWITEMSTRUCT& item, TextPainter& painter) {
	CDCHandle dc(item.hDC);
	const CWindow control(item.hwndItem);
	// The dialog's own colours for a text control, so the preview matches the page in light and dark mode.
	dc.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
	dc.SetBkColor(GetSysColor(COLOR_BTNFACE));
	HBRUSH background = reinterpret_cast<HBRUSH>(::SendMessage(dialog, WM_CTLCOLORSTATIC, reinterpret_cast<WPARAM>(item.hDC), reinterpret_cast<LPARAM>(item.hwndItem)));
	if (background) dc.FillRect(&item.rcItem, background);
	else dc.FillSolidRect(&item.rcItem, GetSysColor(COLOR_BTNFACE));

	const HFONT oldFont = dc.SelectFont(control.GetFont());
	TEXTMETRIC metrics = {};
	dc.GetTextMetrics(&metrics);
	const int lineHeight = metrics.tmHeight + metrics.tmExternalLeading;

	const std::wstring text(pfc::stringcvt::string_os_from_utf8(uGetWindowText(control).c_str()));
	int valueLeft = item.rcItem.left;
	const size_t firstTab = text.find(L'\t');
	const size_t firstEnd = text.find(L'\n');
	if (firstTab != std::wstring::npos && firstTab < firstEnd) {
		valueLeft += painter.Width(dc, std::wstring_view(text).substr(0, firstTab)) + metrics.tmAveCharWidth;
	}
	int top = item.rcItem.top;
	for (size_t start = 0; start <= text.size() && top < item.rcItem.bottom;) {
		size_t end = text.find(L'\n', start);
		if (end == std::wstring::npos) end = text.size();
		const std::wstring_view line = std::wstring_view(text).substr(start, end - start);
		const size_t tab = line.find(L'\t');
		const CRect lineRect(item.rcItem.left, top, item.rcItem.right, top + lineHeight);
		if (tab == std::wstring_view::npos && painter.Width(dc, line) > lineRect.Width()) {
			// A sentence too long for one line, such as the hint for the Rating column, wraps as in a text control.
			CRect rest(item.rcItem.left, top, item.rcItem.right, item.rcItem.bottom);
			dc.SetBkMode(TRANSPARENT);
			dc.DrawText(line.data(), static_cast<int>(line.size()), &rest, DT_WORDBREAK | DT_NOPREFIX);
			break;
		} else if (tab == std::wstring_view::npos) {
			painter.Draw(dc, line, lineRect, TextPainter::Align::Left, true);
		} else {
			if (tab > 0) painter.Draw(dc, line.substr(0, tab), CRect(lineRect.left, lineRect.top, valueLeft, lineRect.bottom), TextPainter::Align::Left, true);
			painter.Draw(dc, line.substr(tab + 1), CRect(valueLeft, lineRect.top, lineRect.right, lineRect.bottom), TextPainter::Align::Left, true);
		}
		top += lineHeight;
		start = end + 1;
	}
	dc.SelectFont(oldFont);
}
