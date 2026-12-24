#include "stdafx.h"

#include "preferences/columns_page.h"

#include "common/tab_lines.h"
#include "view/panels.h"
#include "settings/preferences_pages.h"

// Preferences > Tools > GroupPlaylist > Columns.
// The list holds every column, built-in and custom, in the order of the Columns menu. Move up and Move down change
// that order for any column. It is the order of the menu and of this list only: each panel keeps the order of the
// columns it shows.
// Built-in columns cannot be removed, but their shown name, pattern and alignment can be changed.
// Restore default puts a built-in column back as it came.
// The pattern of the selected column shows as chips, changed as in the preset editor (ChipEditor), or as code while the
// { } button is down. The buttons under it put fields and separators in either.
// The page edits a copy. Apply saves it and updates every panel.

namespace {

const char* const kAlignmentLabels[] = { "Left", "Center", "Right" }; // ui-text

constexpr int kListRows = 8;

std::vector<std::string> BuiltInColumnNames() {
	std::vector<std::string> names;
	for (const ColumnDef& def : BuiltInColumnDefs()) names.push_back(def.name);
	return names;
}

// The names of the built-in columns left out of the Columns menu.
std::vector<std::string> HiddenNames(const std::vector<ColumnDef>& builtInDefs) {
	std::vector<std::string> names;
	for (const ColumnDef& def : builtInDefs) {
		if (!def.showInMenu) names.push_back(def.name);
	}
	return names;
}

std::vector<std::string> SavedHiddenNames() {
	return HiddenNames(BuiltInColumnDefsForMenu(LoadHiddenBuiltInColumns()));
}

std::vector<std::string> NamesOf(const std::vector<ColumnDef>& defs) {
	std::vector<std::string> names;
	for (const ColumnDef& def : defs) names.push_back(def.name);
	return names;
}

// The columns as they come: the built-in ones as listed in column_def.h, then the default custom ones.
std::vector<ColumnDef> DefaultColumnDefs() {
	std::vector<ColumnDef> defs = BuiltInColumnDefs();
	for (const ColumnDef& def : DefaultCustomColumnDefs()) defs.push_back(def);
	return defs;
}

// What the Pattern column of the list says. The Rating and Like columns have no pattern.
std::string PatternText(const ColumnDef& def) {
	if (def.kind == ColumnKind::Rating) return Tr("(stars you click to rate)");
	if (def.kind == ColumnKind::Like) return Tr("(a heart you click to like)");
	return def.pattern;
}

} // namespace

ColumnsDialog* ColumnsDialog::s_open = nullptr;

ColumnsDialog::ColumnsDialog(preferences_page_callback::ptr callback)
	: m_callback(callback), m_reservedNames(BuiltInColumnNames()) {
	SetRows(SavedColumnDefs());
	s_open = this;
}

// Settings were imported: the page drops its edits and shows the saved columns.
void ColumnsDialog::ReloadSaved() {
	SetRows(SavedColumnDefs());
	m_unlockWidths = false;
	if (m_hWnd) FillList(FirstCustomRowOr(0));
	m_callback->on_state_changed();
}

t_uint32 ColumnsDialog::get_state() {
	t_uint32 state = preferences_state::resettable | preferences_state::dark_mode_supported;
	const bool changed = SerializeColumnDefs(CustomColumns()) != SerializeColumnDefs(LoadCustomColumnDefs()) ||
		HiddenBuiltIns() != SavedHiddenNames() ||
		SerializeBuiltInEdits(BuiltInEdits()) != SerializeBuiltInEdits(BuiltInEditsFrom(BuiltInColumnDefs(), SavedBuiltInColumnDefs())) ||
		Order() != NamesOf(SavedColumnDefs()) ||
		(m_unlockWidths && !LoadWidthLockedColumns().empty()) ||
		// Apply is on while a text chip is typed in, which it then takes.
		m_chips.TextPending();
	if (changed) state |= preferences_state::changed;
	return state;
}

void ColumnsDialog::apply() {
	FinishEdits();
	if (!CheckNames()) return;
	SaveHiddenBuiltInColumns(HiddenBuiltIns());
	SaveBuiltInColumnEdits(BuiltInEdits());
	// Before the panels read the columns again (ApplyCustomColumns), so they read them in the new order.
	SaveColumnOrder(Order());
	if (std::exchange(m_unlockWidths, false)) SaveWidthLockedColumns({});
	ApplyCustomColumns(CustomColumns(), Renames());
	for (Row& row : m_rows) row.originalName = row.def.name;
	m_callback->on_state_changed();
}

void ColumnsDialog::reset() {
	SetRows(DefaultColumnDefs());
	m_unlockWidths = true;
	FillList(FirstCustomRowOr(0));
	m_callback->on_state_changed();
}

// defs: every column in list order. Saved custom columns never carry a built-in name (LoadCustomColumnDefs).
void ColumnsDialog::SetRows(const std::vector<ColumnDef>& defs) {
	m_rows.clear();
	for (const ColumnDef& def : defs) {
		const bool builtIn = std::find(m_reservedNames.begin(), m_reservedNames.end(), def.name) != m_reservedNames.end();
		m_rows.push_back({ def, def.name, builtIn });
	}
}

std::vector<int> ColumnsDialog::CustomRows() const {
	std::vector<int> rows;
	for (size_t index = 0; index < m_rows.size(); ++index) {
		if (!m_rows[index].builtIn) rows.push_back(static_cast<int>(index));
	}
	return rows;
}

int ColumnsDialog::FirstCustomRowOr(int fallback) const {
	const std::vector<int> rows = CustomRows();
	return rows.empty() ? fallback : rows.front();
}

std::vector<ColumnDef> ColumnsDialog::CustomColumns() const {
	std::vector<ColumnDef> defs;
	for (const int index : CustomRows()) defs.push_back(m_rows[index].def);
	return defs;
}

// The built-in columns as edited here, in the order of BuiltInColumnDefs whatever their place in the list, so what
// is saved about them does not change when a column only moves.
std::vector<ColumnDef> ColumnsDialog::BuiltInRows() const {
	std::vector<ColumnDef> defs;
	for (const std::string& name : m_reservedNames) {
		for (const Row& row : m_rows) {
			if (row.builtIn && row.def.name == name) defs.push_back(row.def);
		}
	}
	return defs;
}

// The names of all columns in list order: the order of the Columns menu.
std::vector<std::string> ColumnsDialog::Order() const {
	std::vector<std::string> names;
	for (const Row& row : m_rows) names.push_back(row.def.name);
	return names;
}

ColumnDef ColumnsDialog::OriginalBuiltIn(int index) const {
	for (const ColumnDef& def : BuiltInColumnDefs()) {
		if (def.name == m_rows[index].def.name) return def;
	}
	return m_rows[index].def;
}

bool ColumnsDialog::IsEditedRow(int index) const {
	return IsBuiltIn(index) && IsEditedBuiltIn(m_rows[index].def, OriginalBuiltIn(index));
}

std::string ColumnsDialog::KindText(int index) const {
	return Tr(!IsBuiltIn(index) ? "Custom" : IsEditedRow(index) ? "Edited" : "Built-in");
}

std::vector<std::string> ColumnsDialog::HiddenBuiltIns() const { return HiddenNames(BuiltInRows()); }

// Old and new name of every saved custom column that was renamed, so panels keep showing it.
std::vector<std::pair<std::string, std::string>> ColumnsDialog::Renames() const {
	std::vector<std::pair<std::string, std::string>> renames;
	for (const int index : CustomRows()) {
		const Row& row = m_rows[index];
		if (!row.originalName.empty() && row.originalName != row.def.name) renames.push_back({ row.originalName, row.def.name });
	}
	return renames;
}

BOOL ColumnsDialog::OnInitDialog(CWindow, LPARAM) {
	// The popup under a chip lies over the page's controls, which paint around it.
	for (CWindow control = GetWindow(GW_CHILD); control; control = control.GetWindow(GW_HWNDNEXT)) control.ModifyStyle(0, WS_CLIPSIBLINGS);
	m_dark.AddDialogWithControls(*this);
	// libPPUI puts its list after the tab stop before the one it replaces. Nothing is before the first one, so the
	// search goes round to the { } button and the list comes between that button and the link.
	::SetWindowPos(GetDlgItem(IDC_COLUMN_LIST), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
	m_texts.Translate(*this, [this] {
		m_list.SetTitles(ListTitles());
		FillAlignments();
		ShowCodeButton();
		FillList(m_list.Selected());
		m_chips.RelayoutPopup();
		m_fieldPane.Relayout();
	});
	AttachSyntaxLink(m_syntaxLink, GetDlgItem(IDC_COLUMN_SYNTAX), m_dark);
	m_list.Attach(GetDlgItem(IDC_COLUMN_LIST), ListTitles(), 1);
	FillAlignments();
	CreatePatternEditor();
	// The custom columns are what people come here to change, so the page opens on the first of them.
	FillList(FirstCustomRowOr(0));
	m_list.ShowRows(kListRows);
	m_list.Select(m_list.Selected());
	return FALSE;
}

std::vector<std::wstring> ColumnsDialog::ListTitles() {
	return { TrW("Name"), TrW("Pattern"), TrW("Kind") };
}

void ColumnsDialog::FillAlignments() {
	CComboBox alignment(GetDlgItem(IDC_COLUMN_ALIGN));
	alignment.ResetContent();
	for (const char* label : kAlignmentLabels) alignment.AddString(TrW(label).c_str());
}

// Destroyed with the top window, or before it when another page takes this one's place.
void ColumnsDialog::OnDestroy() {
	if (m_codeTip.IsWindow()) m_codeTip.DestroyWindow();
	m_codeTip.m_hWnd = nullptr;
	SetMsgHandled(FALSE);
}

// A press beside the controls.
void ColumnsDialog::OnLButtonDown(UINT, CPoint) {
	FinishEdits();
	SetMsgHandled(FALSE);
}

void ColumnsDialog::RowChanged(int index) {
	m_list.SetText(index, 1, PatternText(m_rows[index].def));
	m_list.SetText(index, 2, KindText(index));
	ShowControl(GetDlgItem(IDC_COLUMN_RESTORE), IsEditedRow(index));
	m_callback->on_state_changed();
}

// A control with the focus gives it to the list as it hides, so the keyboard still has a place on the page.
void ColumnsDialog::ShowControl(CWindow control, bool show) {
	if (!show) {
		const HWND focus = ::GetFocus();
		if (focus && (focus == control.m_hWnd || control.IsChild(focus))) GetDlgItem(IDC_COLUMN_LIST).SetFocus();
	}
	control.ShowWindow(show ? SW_SHOWNA : SW_HIDE);
}

bool ColumnsDialog::IsClickRow(int index) const {
	return index >= 0 && index < static_cast<int>(m_rows.size()) && IsClickColumn(m_rows[index].def.kind);
}

void ColumnsDialog::FillList(int select) {
	std::vector<std::vector<std::string>> texts;
	std::vector<bool> checks;
	for (size_t index = 0; index < m_rows.size(); ++index) {
		const ColumnDef& def = m_rows[index].def;
		texts.push_back({ ColumnTitle(def), PatternText(def), KindText(static_cast<int>(index)) });
		checks.push_back(def.showInMenu);
	}
	m_list.Fill(texts, checks, select);
	LoadFields();
}

int ColumnsDialog::SelectedIndex() const {
	const int index = m_list.Selected();
	return index >= 0 && index < static_cast<int>(m_rows.size()) ? index : -1;
}

void ColumnsDialog::LoadFields() {
	const int index = SelectedIndex();
	const bool hasRow = index >= 0;
	const bool custom = hasRow && !IsBuiltIn(index);
	m_shown = index;
	// The Rating and Like columns' look comes from code, which also sets where it sits, so they keep their alignment.
	const bool clicked = IsClickRow(index);
	m_loadingFields = true;
	uSetDlgItemText(m_hWnd, IDC_COLUMN_NAME, hasRow ? ColumnTitle(m_rows[index].def).c_str() : "");
	CComboBox(GetDlgItem(IDC_COLUMN_ALIGN)).SetCurSel(hasRow ? static_cast<int>(m_rows[index].def.alignment) : -1);
	m_loadingFields = false;
	GetDlgItem(IDC_COLUMN_NAME).EnableWindow(hasRow);
	GetDlgItem(IDC_COLUMN_ALIGN).EnableWindow(hasRow && !clicked);
	GetDlgItem(IDC_COLUMN_DELETE).EnableWindow(custom);
	// A copy of the Rating or Like column would be an empty text column, because its look comes from code, not a pattern.
	GetDlgItem(IDC_COLUMN_DUPLICATE).EnableWindow(hasRow && !clicked);
	GetDlgItem(IDC_COLUMN_UP).EnableWindow(index > 0);
	GetDlgItem(IDC_COLUMN_DOWN).EnableWindow(hasRow && index + 1 < static_cast<int>(m_rows.size()));

	if (clicked) {
		const char* note = m_rows[index].def.kind == ColumnKind::Rating ? Tr("Stars you click to rate. This column has no pattern.")
			: Tr("A heart you click to like. This column has no pattern.");
		uSetDlgItemText(m_hWnd, IDC_COLUMN_NOTE, note);
	}
	ShowControl(GetDlgItem(IDC_COLUMN_NOTE), clicked);
	for (const CWindow control : { GetDlgItem(IDC_COLUMN_BOX), CWindow(m_chipPane), GetDlgItem(IDC_COLUMN_CODE), GetDlgItem(IDC_COLUMN_PREVIEW), CWindow(m_fieldPane) }) {
		ShowControl(control, !clicked);
	}
	ShowControl(GetDlgItem(IDC_COLUMN_RESTORE), IsEditedRow(index));
	GetDlgItem(IDC_COLUMN_CODE).EnableWindow(hasRow);
	// Its edge shows the focus only while the pattern can be changed.
	GetDlgItem(IDC_COLUMN_BOX).Invalidate();
	ShowPattern();
	UpdatePreview();
}

LRESULT ColumnsDialog::OnListChanged(LPNMHDR header) {
	switch (m_list.Classify(header)) {
	case CheckedList::Change::Selection:
		FinishEdits();
		LoadFields();
		break;
	case CheckedList::Change::Check: {
		const int index = reinterpret_cast<const NMLISTVIEW*>(header)->iItem;
		if (index >= 0 && index < static_cast<int>(m_rows.size())) {
			m_rows[index].def.showInMenu = m_list.IsChecked(index);
			m_callback->on_state_changed();
		}
		break;
	}
	default:
		break;
	}
	return 0;
}

void ColumnsDialog::OnFieldChanged(UINT, int id, CWindow) {
	const int index = SelectedIndex();
	if (m_loadingFields || index < 0) return;
	ColumnDef& def = m_rows[index].def;
	pfc::string8 text;
	if (id == IDC_COLUMN_NAME) {
		uGetDlgItemText(m_hWnd, IDC_COLUMN_NAME, text);
		const std::string given = FieldText(text.c_str());
		// A built-in column keeps its name, which panels find it by, and shows the given one.
		// An empty name or the built-in one shows the built-in name in the current language again.
		if (IsBuiltIn(index)) {
			def.title = given.empty() || given == def.name || given == Tr(def.name.c_str()) ? "" : given;
		} else {
			def.name = given;
		}
		m_list.SetText(index, 0, ColumnTitle(def));
	} else {
		if (IsClickColumn(def.kind)) return;
		const int alignment = CComboBox(GetDlgItem(IDC_COLUMN_ALIGN)).GetCurSel();
		if (alignment >= 0) def.alignment = static_cast<ColumnAlignment>(alignment);
	}
	RowChanged(index);
}

// base, then "base 2", "base 3" and so on, until no column has the name.
std::string ColumnsDialog::UnusedName(const std::string& base) const {
	for (int number = 1;; ++number) {
		const std::string candidate = number == 1 ? base : base + " " + std::to_string(number);
		bool taken = false;
		for (const Row& row : m_rows) taken = taken || row.def.name == candidate;
		if (!taken) return candidate;
	}
}

void ColumnsDialog::InsertCustom(ColumnDef def) {
	const int selected = SelectedIndex();
	const int index = selected >= 0 ? selected + 1 : static_cast<int>(m_rows.size());
	def.kind = ColumnKind::Text;
	def.showInMenu = true;
	m_rows.insert(m_rows.begin() + index, Row{ def, "", false });
	FillList(index);
	m_callback->on_state_changed();
	CEdit name(GetDlgItem(IDC_COLUMN_NAME));
	name.SetFocus();
	name.SetSel(0, -1);
}

void ColumnsDialog::OnNew(UINT, int, CWindow) {
	FinishEdits();
	InsertCustom({ UnusedName(Tr("New column")), "", ColumnAlignment::Left, 100 });
}

void ColumnsDialog::OnDuplicate(UINT, int, CWindow) {
	const int index = SelectedIndex();
	if (index < 0 || IsClickColumn(m_rows[index].def.kind)) return;
	FinishEdits();
	ColumnDef copy = m_rows[index].def;
	copy.name = UnusedName(ColumnTitle(copy) + Tr(" copy"));
	copy.title.clear();
	InsertCustom(copy);
}

// The selected built-in column as it came, still in or out of the menu as the user ticked it.
void ColumnsDialog::OnRestore(UINT, int, CWindow) {
	FinishEdits();
	const int index = SelectedIndex();
	if (!IsEditedRow(index)) return;
	ColumnDef original = OriginalBuiltIn(index);
	original.showInMenu = m_rows[index].def.showInMenu;
	m_rows[index].def = original;
	FillList(index);
	m_callback->on_state_changed();
}

void ColumnsDialog::OnDelete(UINT, int, CWindow) {
	FinishEdits();
	const int index = SelectedIndex();
	if (index < 0 || IsBuiltIn(index)) return;
	m_rows.erase(m_rows.begin() + index);
	FillList((std::min)(index, static_cast<int>(m_rows.size()) - 1));
	m_callback->on_state_changed();
}

void ColumnsDialog::OnMove(UINT, int id, CWindow) {
	FinishEdits();
	const int index = SelectedIndex();
	if (index < 0) return;
	const int step = id == IDC_COLUMN_UP ? -1 : 1;
	const int moved = MoveItem(m_rows, index, step);
	if (moved == index) return;
	FillList(moved);
	m_callback->on_state_changed();
}

// The title formatting reference that ships with foobar2000.
void ColumnsDialog::OnSyntaxHelp(UINT, int, CWindow) {
	standard_commands::main_titleformat_help();
}

// A bad name is shown and nothing is saved, so the user can fix it and press Apply again.
bool ColumnsDialog::CheckNames() {
	const ColumnNameCheck check = CheckColumnNames(CustomColumns(), m_reservedNames);
	if (check.problem == ColumnNameProblem::None) return true;
	const std::wstring message = TrW(
		check.problem == ColumnNameProblem::Empty ? "Every column needs a name. The columns were not saved." :
		check.problem == ColumnNameProblem::BuiltIn ? "This name belongs to a built-in column. Choose another name. The columns were not saved." :
		"Two columns have this name. Choose another name. The columns were not saved.");
	if (m_hWnd != NULL) {
		m_list.Select(CustomRows()[check.index]);
		LoadFields();
		MessageBox(message.c_str(), TrW("Columns").c_str(), MB_OK | MB_ICONWARNING);
		GetDlgItem(IDC_COLUMN_NAME).SetFocus();
	}
	return false;
}

namespace {

class ColumnsPage : public preferences_page_impl<ColumnsDialog> {
public:
	const char* get_name() override { return Tr("Columns"); }
	GUID get_guid() override { return guid_columns_page; }
	GUID get_parent_guid() override { return guid_preferences_page; }
};

preferences_page_factory_t<ColumnsPage> g_columns_page_factory;

} // namespace

void ReloadColumnsPage() {
	if (ColumnsDialog::s_open) ColumnsDialog::s_open->ReloadSaved();
}

void ShowColumnsPage() {
	ui_control::get()->show_preferences(guid_columns_page);
}
