#pragma once

#include <string>
#include <utility>
#include <vector>

// The list at the top of the Columns preferences page. One row per item, with a check box
// that says whether the item is listed in the panel header's menu.
//
// Attach after the dark mode hooks are added: they replace the dialog's list view with their own list,
// which takes the same messages.
class CheckedList {
public:
	// One column per title. The column wide takes the width the others leave; those are as wide as their longest text.
	void Attach(HWND list, const std::vector<std::wstring>& titles, int wide) {
		m_list = list;
		m_titles = titles;
		m_wide = wide;
		m_list.SetExtendedListViewStyle(LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT);
		int index = 0;
		for (const std::wstring& title : titles) m_list.InsertColumn(index++, title.c_str(), LVCFMT_LEFT, 0);
	}

	// Makes the list as tall as this many rows under its titles. It takes a row to measure.
	void SetTitles(const std::vector<std::wstring>& titles) {
		for (size_t index = 0; index < titles.size(); ++index) {
			LVCOLUMN column = { LVCF_TEXT };
			column.pszText = const_cast<wchar_t*>(titles[index].c_str());
			m_list.SetColumn(static_cast<int>(index), &column);
		}
	}

	void ShowRows(int count) {
		CRect row, header, window, client;
		if (!m_list.GetItemRect(0, row, LVIR_BOUNDS)) return;
		m_list.GetHeader().GetWindowRect(header);
		m_list.GetWindowRect(window);
		m_list.GetClientRect(client);
		const int frame = window.Height() - client.Height();
		m_list.SetWindowPos(nullptr, 0, 0, window.Width(), frame + header.Height() + count * row.Height(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
	}

	// Each row is its column texts. Notifications sent while filling are not reported to the page.
	void Fill(const std::vector<std::vector<std::string>>& rows, const std::vector<bool>& checks, int select) {
		m_filling = true;
		m_list.SetRedraw(FALSE);
		m_list.DeleteAllItems();
		for (size_t row = 0; row < rows.size(); ++row) {
			const int index = static_cast<int>(row);
			m_list.InsertItem(index, Wide(rows[row].empty() ? std::string() : rows[row][0]).c_str());
			for (size_t column = 1; column < rows[row].size(); ++column) {
				m_list.SetItemText(index, static_cast<int>(column), Wide(rows[row][column]).c_str());
			}
			m_list.SetCheckState(index, checks[row] ? TRUE : FALSE);
		}
		if (!rows.empty()) FitColumns();
		if (!rows.empty()) Select((std::max)(0, (std::min)(select, static_cast<int>(rows.size()) - 1)));
		m_list.SetRedraw(TRUE);
		m_list.Invalidate();
		m_filling = false;
	}

	void SetText(int row, int column, const std::string& text) {
		m_list.SetItemText(row, column, Wide(text).c_str());
		if (column == m_wide || m_list.GetColumnWidth(column) == FittingWidth(column)) return;
		// The columns change one after another; in between, the list would show a scroll bar.
		m_list.SetRedraw(FALSE);
		FitColumns();
		m_list.SetRedraw(TRUE);
		m_list.Invalidate();
	}

	// -1 when no row is selected.
	int Selected() const {
		return m_list.GetNextItem(-1, LVNI_SELECTED);
	}

	void Select(int row) {
		m_list.SetItemState(row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
		m_list.EnsureVisible(row, FALSE);
	}

	bool IsChecked(int row) const {
		return m_list.GetCheckState(row) != FALSE;
	}

	enum class Change { None, Selection, Check };

	// What an LVN_ITEMCHANGED notification from the list means for the page.
	Change Classify(LPNMHDR header) const {
		if (m_filling) return Change::None;
		const NMLISTVIEW* change = reinterpret_cast<const NMLISTVIEW*>(header);
		if ((change->uChanged & LVIF_STATE) == 0) return Change::None;
		const UINT flipped = change->uNewState ^ change->uOldState;
		if ((flipped & LVIS_STATEIMAGEMASK) != 0) return Change::Check;
		if ((flipped & LVIS_SELECTED) != 0) return Change::Selection;
		return Change::None;
	}

	static std::wstring Wide(const std::string& text) {
		return std::wstring(pfc::stringcvt::string_os_from_utf8(text.c_str()).get_ptr());
	}

private:
	// As wide as the column's title and texts need. The list has a row.
	int FittingWidth(int column) const {
		CRect item, client;
		m_list.GetItemRect(0, item, LVIR_BOUNDS);
		m_list.GetClientRect(client);
		CClientDC screen(nullptr);
		// Room beside a text: the list keeps 4 pixels at 96 DPI free of it on each side, and as much more shows that it ends.
		const int room = MulDiv(8, screen.GetDeviceCaps(LOGPIXELSX), 96);
		int width = m_list.GetStringWidth(m_titles[column].c_str());
		for (int row = 0; row < m_list.GetItemCount(); ++row) {
			CString text;
			m_list.GetItemText(row, column, text);
			width = (std::max)(width, m_list.GetStringWidth(text));
		}
		// The check box is a square as tall as the row, before the first column's text.
		if (column == 0) width += item.Height();
		// A very long name does not push the others out.
		return (std::min)(width + 2 * room, client.Width() / 2);
	}

	void FitColumns() {
		for (int column = 0; column < static_cast<int>(m_titles.size()); ++column) {
			if (column != m_wide) m_list.SetColumnWidth(column, FittingWidth(column));
		}
		m_list.SetColumnWidth(m_wide, LVSCW_AUTOSIZE_USEHEADER);
	}

	CListViewCtrl m_list;
	std::vector<std::wstring> m_titles;
	int m_wide = 0;
	bool m_filling = false;
};

// Moves the item at index one place up (step -1) or down (step 1). Returns where it went,
// or index itself when it is already at that end.
template <typename T>
int MoveItem(std::vector<T>& items, int index, int step) {
	const int target = index + step;
	if (index < 0 || target < 0 || target >= static_cast<int>(items.size())) return index;
	std::swap(items[static_cast<size_t>(index)], items[static_cast<size_t>(target)]);
	return target;
}
