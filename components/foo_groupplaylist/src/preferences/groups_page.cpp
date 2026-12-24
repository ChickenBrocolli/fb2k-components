#include "stdafx.h"

#include <helpers/atl-misc.h>
#include <helpers/DarkMode.h>
#include <libPPUI/CListControl-Cells.h>
#include <libPPUI/CListControlOwnerData.h>

#include "preset_editor/preset_editor.h"
#include "view/panels.h"
#include "settings/preferences_pages.h"
#include "groups/preset_draft.h"
#include "groups/preset_store.h"
#include "groups/preset_users.h"
#include "resource.h"
#include "language/ui_language.h"
#include "text/text_painter.h"

// Preferences > Tools > GroupPlaylist > Groups: the list of group presets, and the playlists that use each.
// The page keeps the list in a draft (PresetDraft) until Apply: the order, removed presets and the presets chosen for
// playlists.
// The panels show the presets chosen for playlists at once, while the page is open (ShowChoices): Apply keeps them, and
// a page closed without Apply, Reset or a menu pick leaves the panels with their own presets again.
// A preset itself is edited in the preset editor (preset_editor.h), which saves it at once, so the page does not change
// what the panels show. After Reset the page's list waits for Apply as a whole, and the editor changes only the list
// (EditorSavesAtOnce).

namespace {

// The preset the page selects when it opens, and whether its editor opens then too, at its Cover part. ShowGroupsPage
// sets them.
std::string g_presetToSelect;
bool g_editOnOpen = false;

// Posted to the page to open the editor of the selected preset once Preferences is on screen.
constexpr UINT kEditSelectedMessage = WM_APP + 1;

// The handle a preset row is dragged by: two columns of three dots, in the row's text colour.
class GripCell : public CListCell {
public:
	void DrawContent(DrawContentArg_t const& arg) override {
		CDCHandle dc = arg.dc;
		const CRect& rect = arg.subItemRect;
		const int dot = (std::max)(2, rect.Height() / 8);
		const int step = dot * 2;
		const int left = rect.left + (rect.Width() - dot - step) / 2;
		const int top = rect.top + (rect.Height() - dot - 2 * step) / 2;
		const COLORREF color = dc.GetTextColor();
		for (int column = 0; column < 2; ++column) {
			for (int row = 0; row < 3; ++row) dc.FillSolidRect(left + column * step, top + row * step, dot, dot, color);
		}
	}
};

// The Playlists cell of the row the active playlist uses: what the active playlist shows, the default's word or its
// name, in bold, and the rest as in any cell (PresetUsersText). The bold part is drawn and measured in the list's own
// font made bold. That font (Tahoma) has no Korean letters; Windows draws them from Malgun Gothic, which has a bold face
// of its own.
class ActivePlaylistCell : public CListCell_Text {
public:
	// The bold part of the text, in UTF-16 units.
	size_t boldFrom = 0;
	size_t boldTo = 0;

	void DrawContent(DrawContentArg_t const& arg) override {
		CDCHandle dc = arg.dc;
		const std::wstring_view text(arg.text);
		const size_t from = (std::min)(boldFrom, text.size());
		const size_t to = (std::max)(from, (std::min)(boldTo, text.size()));
		CRect rect = arg.rcText;
		const auto draw = [&](std::wstring_view part) {
			if (part.empty() || rect.Width() <= 0) return;
			const int width = m_painter.Width(dc, part);
			m_painter.Draw(dc, part, rect, TextPainter::Align::Left, true);
			rect.left = (std::min)(rect.right, rect.left + width);
		};
		draw(text.substr(0, from));
		const HFONT regular = dc.SelectFont(BoldOf(dc.GetCurrentFont()));
		draw(text.substr(from, to - from));
		dc.SelectFont(regular);
		draw(text.substr(to));
	}

private:
	// The list's font with the bold weight, made again when the list's font changes (another DPI).
	HFONT BoldOf(HFONT font) {
		LOGFONTW logFont = {};
		if (!font || !GetObjectW(font, sizeof(logFont), &logFont)) return font;
		if (m_bold.IsNull() || memcmp(&logFont, &m_boldOf, sizeof(logFont)) != 0) {
			if (!m_bold.IsNull()) m_bold.DeleteObject();
			m_boldOf = logFont;
			logFont.lfWeight = FW_BOLD;
			m_bold.CreateFontIndirect(&logFont);
		}
		return m_bold.IsNull() ? font : static_cast<HFONT>(m_bold);
	}

	TextPainter m_painter;
	LOGFONTW m_boldOf = {};
	CFont m_bold;
};

enum PresetColumn : size_t { kGripColumn, kNameColumn, kPlaylistsColumn };

class GroupsDialog : public CDialogImpl<GroupsDialog>, public preferences_page_instance,
                     private IListControlOwnerDataSource, private IListControlOwnerDataCells, private playlist_callback_impl_base {
public:
	enum { IDD = IDD_GROUPS_PAGE };

	explicit GroupsDialog(preferences_page_callback::ptr callback)
		: playlist_callback_impl_base(flag_on_playlist_activate | flag_on_playlist_created | flag_on_playlists_reorder | flag_on_playlists_removed |
		                              flag_on_playlist_renamed),
		  m_callback(callback), m_list(this, this) {
		const std::vector<GroupPreset> presets = LoadPresets();
		m_draft = DraftOf(presets, FindPresetByName(presets, g_presetToSelect).value_or(0));
		m_editOnOpen = g_editOnOpen;
		s_open = this;
		g_presetToSelect.clear();
		g_editOnOpen = false;
	}

	// ShowGroupsPage while the page is open already.
	void SelectPreset(const std::string& name, bool editCover) {
		if (!m_hWnd) return;
		if (const std::optional<size_t> row = FindPresetByName(DraftPresets(m_draft), name)) {
			m_draft.selected = *row;
			FillList();
		}
		if (editCover) PostMessage(kEditSelectedMessage);
	}

	t_uint32 get_state() override {
		t_uint32 state = preferences_state::resettable | preferences_state::dark_mode_supported;
		if (!m_draft.choices.empty() || SerializePresets(DraftPresets(m_draft)) != SerializePresets(LoadPresets())) state |= preferences_state::changed;
		return state;
	}

	void apply() override {
		std::vector<std::pair<std::string, std::string>> chosen;
		for (const PresetDraft::Choice& choice : m_draft.choices) chosen.push_back({ choice.playlist, m_draft.rows[choice.row].preset.name });
		ApplyGroupPresets(DraftPresets(m_draft), DraftRenames(m_draft));
		MarkDraftSaved(m_draft);
		for (const auto& [playlist, name] : chosen) UseChosenPreset(playlist, name);
		ShowChoices();
		ShowPlaylists();
		m_callback->on_state_changed();
	}

	void ShowChoices() {
		ShowGroupsPageChoices(m_hWnd ? ChoicePreviews(m_draft) : std::vector<ChoicePreview>());
	}

	// The playlists, or the presets the panels show, changed (ShowGroupsPagePlaylists and the playlist callbacks).
	void ShowPlaylists() {
		if (!m_hWnd) return;
		UpdateUsers();
		m_list.Invalidate();
		EnableButtons();
	}

	// The panel's Groups menu gave the active playlist a preset, which replaces the page's choice for it. The panels take
	// the page's choices again even when none is dropped: a default chosen here and not applied no longer shows for the
	// playlist once it has a preset of its own.
	void TakeMenuChoice() {
		const std::string playlist = ActivePlaylistKey();
		const bool dropped = ChosenRow(m_draft, playlist).has_value();
		DropChoice(m_draft, playlist);
		ShowChoices();
		if (dropped) m_callback->on_state_changed();
		ShowPlaylists();
	}

	~GroupsDialog() { if (s_open == this) s_open = nullptr; }

	static GroupsDialog* s_open;

	// Settings were imported: the page drops its edits and shows the saved presets.
	void ReloadSaved() {
		m_draft = DraftOf(LoadPresets(), 0);
		if (m_hWnd) FillList();
		ShowChoices();
		m_callback->on_state_changed();
	}

	void reset() override {
		m_draft = ResetDraft(DefaultGroupPresets());
		FillList();
		ShowChoices();
		m_callback->on_state_changed();
	}

	BEGIN_MSG_MAP_EX(GroupsDialog)
		MSG_WM_INITDIALOG(OnInitDialog)
		MSG_WM_DESTROY(OnDestroy)
		MESSAGE_HANDLER_EX(kEditSelectedMessage, OnEditSelected)
		COMMAND_ID_HANDLER_EX(IDC_PRESET_EDIT, OnEdit)
		COMMAND_ID_HANDLER_EX(IDC_PRESET_USE, OnUse)
		COMMAND_ID_HANDLER_EX(IDC_PRESET_DEFAULT, OnSetDefault)
		COMMAND_ID_HANDLER_EX(IDC_PRESET_ADD_NEW, OnAddNew)
		COMMAND_ID_HANDLER_EX(IDC_PRESET_NEW, OnAddCopy)
		COMMAND_ID_HANDLER_EX(IDC_PRESET_DELETE, OnDelete)
	END_MSG_MAP()

private:
	// libPPUI's list control replaces the list view of the template, for its drag to reorder. Made before the dark mode
	// hooks are added, so they theme it rather than the list view.
	BOOL OnInitDialog(CWindow, LPARAM) {
		m_list.CreateInDialog(*this, IDC_PRESET_LIST);
		m_list.SetSelectionModeSingle();
		m_dark.AddDialogWithControls(*this);
		constexpr float kGripWidth = 18;
		m_list.AddColumnF("", kGripWidth);
		m_list.AddColumn(Tr("Name"), 0);
		m_list.AddColumnAutoWidth(Tr("Playlists"));
		m_texts.Translate(*this, [this] {
			m_list.SetColumn(kNameColumn, Tr("Name"));
			m_list.SetColumn(kPlaylistsColumn, Tr("Playlists"));
			FillList();
		});
		FillList();
		if (m_editOnOpen) PostMessage(kEditSelectedMessage);
		return FALSE;
	}

	// Cancel, closing Preferences, or foobar2000 closing: the choices not applied go, and the panels show their own
	// presets again. OK applies first.
	void OnDestroy() {
		ShowGroupsPageChoices({});
		SetMsgHandled(FALSE);
	}

	LRESULT OnEditSelected(UINT, WPARAM, LPARAM) {
		if (const int index = SelectedIndex(); index >= 0) EditRow(static_cast<size_t>(index), true);
		return 0;
	}

	// The list reads the draft (IListControlOwnerDataSource), so it is reloaded after the rows changed.
	void FillList() {
		UpdateUsers();
		{
			pfc::vartoggle_t<bool> filling(m_fillingList, true);
			m_list.ReloadData();
			FitNameColumn();
			if (const int index = SelectedIndex(); index >= 0) {
				m_list.SelectSingle(static_cast<size_t>(index));
				m_list.EnsureItemVisible(static_cast<size_t>(index));
			}
		}
		EnableButtons();
	}

	// The Name column is as wide as its title and the names need, up to half the list, so a very long name does not push
	// the playlists out (as CheckedList does on the Columns page). The Playlists column takes the rest. A width the user
	// dragged stays until the names need another one.
	void FitNameColumn() {
		CRect client;
		m_list.GetClientRect(&client);
		const uint32_t needed = (std::max)(m_list.GetOptimalColumnWidthFixed(Tr("Name")), m_list.GetOptimalColumnWidth(kNameColumn));
		const uint32_t width = (std::min)(needed, static_cast<uint32_t>(client.Width() / 2));
		if (width == m_nameWidth) return;
		m_nameWidth = width;
		m_list.ResizeColumn(kNameColumn, width);
		m_list.ResizeColumn(kPlaylistsColumn, CListControlOwnerDataCells::columnWidthAuto);
	}

	// A panel always needs a preset to show, so the last one stays. "Use for this playlist" needs playlists that keep a
	// preset of their own, and an active playlist that does not show the selected preset already. "Set as default" needs
	// a row that is not the default already.
	void EnableButtons() {
		const int selected = SelectedIndex();
		const bool hasRow = selected >= 0;
		const PresetUsers* users = hasRow && static_cast<size_t>(selected) < m_users.size() ? &m_users[selected] : nullptr;
		const bool hasPlaylist = playlist_manager::get()->get_active_playlist() != pfc_infinite;
		const bool usesIt = users && (users->activeFirst || users->activeFollows);
		GetDlgItem(IDC_PRESET_EDIT).EnableWindow(hasRow);
		GetDlgItem(IDC_PRESET_USE).EnableWindow(hasRow && hasPlaylist && LoadViewSettings().presetPerPlaylist && !usesIt);
		GetDlgItem(IDC_PRESET_DEFAULT).EnableWindow(hasRow && !(users && users->isDefault));
		GetDlgItem(IDC_PRESET_DELETE).EnableWindow(m_draft.rows.size() > 1 && hasRow);
	}

	size_t listGetItemCount(ctx_t) override {
		return m_draft.rows.size();
	}

	pfc::string8 listGetSubItemText(ctx_t, size_t item, size_t subItem) override {
		if (item >= m_draft.rows.size()) return "";
		const GroupPreset& preset = m_draft.rows[item].preset;
		switch (subItem) {
		case kNameColumn: return preset.name.c_str();
		case kPlaylistsColumn: return item < m_userLines.size() ? m_userLines[item].text.c_str() : "";
		default: return "";
		}
	}

	// A screen reader names a row by its preset, not by the empty grip.
	pfc::string8 listGetAccText(ctx_t ctx, size_t item) override {
		return listGetSubItemText(ctx, item, kNameColumn);
	}

	CListControl::cellType_t listCellType(cellsCtx_t, size_t item, size_t subItem) override {
		static GripCell grip;
		switch (subItem) {
		case kGripColumn: return &grip;
		case kPlaylistsColumn: if (item < m_userLines.size() && m_userLines[item].boldTo > m_userLines[item].boldFrom) return &m_activeCell; [[fallthrough]];
		default: return &PFC_SINGLETON(CListCell_Text);
		}
	}

	// Who uses each row, read again when the rows or the playlists changed. Playlists keep the name a preset was saved
	// under, so a row renamed on the page keeps its playlists.
	void UpdateUsers() {
		std::vector<std::string> savedNames;
		for (const PresetDraft::Row& row : m_draft.rows) savedNames.push_back(row.savedName);
		const t_size active = playlist_manager::get()->get_active_playlist();
		std::vector<PlaylistGrouping> playlists = PlaylistGroupings();
		for (size_t index = 0; index < playlists.size(); ++index) playlists[index].chosenRow = ChosenRow(m_draft, PlaylistKey(index));
		m_users = PresetUsersOf(savedNames, playlists, active == pfc_infinite ? std::nullopt : std::optional<size_t>(active),
			DefaultPresetInUse(), LoadViewSettings().presetPerPlaylist, ChosenRow(m_draft, kDefaultChoice));
		m_userLines.clear();
		const auto wideLength = [](const std::string& text, size_t bytes) {
			return pfc::stringcvt::string_wide_from_utf8(text.substr(0, bytes).c_str()).length();
		};
		for (const PresetUsers& users : m_users) {
			m_userLines.push_back(PresetUsersText(users, Tr("(default)")));
			const PresetUsersLine& line = m_userLines.back();
			if (line.boldTo <= line.boldFrom) continue;
			m_activeCell.boldFrom = wideLength(line.text, line.boldFrom);
			m_activeCell.boldTo = wideLength(line.text, line.boldTo);
		}
	}

	void on_playlist_activate(t_size, t_size) override { ShowPlaylists(); }
	void on_playlist_created(t_size, const char*, t_size) override { ShowPlaylists(); }
	void on_playlists_reorder(const t_size*, t_size) override { ShowPlaylists(); }
	void on_playlists_removed(const bit_array&, t_size, t_size) override { ShowPlaylists(); }
	void on_playlist_renamed(t_size, const char*, t_size) override { ShowPlaylists(); }

	// A row stays selected: a click below the rows selects none, and the row comes back.
	void listSelChanged(ctx_t) override {
		if (m_fillingList) return;
		const size_t selected = m_list.GetSingleSel();
		if (selected >= m_draft.rows.size()) {
			if (const int index = SelectedIndex(); index >= 0) {
				pfc::vartoggle_t<bool> filling(m_fillingList, true);
				m_list.SelectSingle(static_cast<size_t>(index));
			}
			return;
		}
		m_draft.selected = selected;
		EnableButtons();
	}

	// A double-click or Enter on a row.
	void listItemAction(ctx_t, size_t item) override {
		if (item >= m_draft.rows.size()) return;
		m_draft.selected = item;
		EditRow(item);
	}

	bool listCanReorderItems(ctx_t) override {
		return true;
	}

	// A drag or Alt+Up / Alt+Down. The selected preset stays the same.
	bool listReorderItems(ctx_t, const size_t* order, size_t count) override {
		ReorderDraftRows(m_draft, std::vector<size_t>(order, order + count));
		UpdateUsers();
		m_callback->on_state_changed();
		return true;
	}

	// Alt+Up and Alt+Down move the selected row, for those who cannot drag.
	bool listKeyDown(ctx_t, UINT key, UINT, UINT) override {
		if ((key != VK_UP && key != VK_DOWN) || GetKeyState(VK_MENU) >= 0) return false;
		const int index = SelectedIndex();
		if (index < 0) return true;
		const std::optional<std::vector<size_t>> order = OrderMovingRow(m_draft.rows.size(), static_cast<size_t>(index), key == VK_UP ? -1 : 1);
		if (!order) return true;
		m_list.RequestReorder(order->data(), order->size());
		m_list.EnsureItemVisible(*m_draft.selected);
		return true;
	}

	int SelectedIndex() const {
		return m_draft.selected && *m_draft.selected < m_draft.rows.size() ? static_cast<int>(*m_draft.selected) : -1;
	}

	// As the panel's Groups menu does, but saved with Apply; it is here for a panel whose column titles, and so the
	// menu, are hidden. The panels show the preset and the bold name moves to the row at once.
	void OnUse(UINT, int, CWindow) {
		const int selected = SelectedIndex();
		const t_size active = playlist_manager::get()->get_active_playlist();
		if (selected < 0 || active == pfc_infinite) return;
		ChooseRow(m_draft, ActivePlaylistKey(), static_cast<size_t>(selected), PlaylistGroupings()[active].picked, DefaultPresetInUse());
		ShowChoices();
		ShowPlaylists();
		m_callback->on_state_changed();
	}

	// The selected row becomes the default when Apply saves it. The panels show it at once for the playlists that show
	// the default, and the word moves to the row.
	void OnSetDefault(UINT, int, CWindow) {
		const int selected = SelectedIndex();
		if (selected < 0) return;
		ChooseRow(m_draft, kDefaultChoice, static_cast<size_t>(selected), std::nullopt, DefaultPresetInUse());
		ShowChoices();
		ShowPlaylists();
		m_callback->on_state_changed();
	}

	// A choice is kept per playlist, under its GUID; with one preset for all playlists, as the default (kDefaultChoice).
	static std::string PlaylistKey(t_size playlist) {
		if (playlist == pfc_infinite || !LoadViewSettings().presetPerPlaylist) return {};
		return pfc::print_guid(playlist_manager_v5::get()->playlist_get_guid(playlist)).c_str();
	}

	static std::string ActivePlaylistKey() {
		return PlaylistKey(playlist_manager::get()->get_active_playlist());
	}

	// As the Groups menu of the panel header does. A choice for a playlist that is no longer active is remembered for it.
	static void UseChosenPreset(const std::string& playlistKey, const std::string& name) {
		if (playlistKey == kDefaultChoice) {
			UseDefaultPreset(name);
			return;
		}
		if (playlistKey == ActivePlaylistKey()) {
			UsePresetForActivePlaylist(name);
			return;
		}
		const t_size playlist = playlist_manager_v5::get()->find_playlist_by_guid(pfc::GUID_from_text(playlistKey.c_str()));
		if (playlist != pfc_infinite) SetPlaylistPreset(playlist, name);
	}

	void OnEdit(UINT, int, CWindow) {
		if (const int index = SelectedIndex(); index >= 0) EditRow(static_cast<size_t>(index));
	}

	// The editor saves the preset itself, in the saved presets and in the row; the row's place stays the page's.
	void EditRow(size_t row, bool coverOpen = false) {
		const PresetDraft::Row& shown = m_draft.rows[row];
		PresetEditorRequest request{ shown.preset, shown.savedName, NameChecker(row), {}, coverOpen };
		request.save = [this, row](const GroupPreset& edited) {
			if (!EditorSavesAtOnce(m_draft)) {
				TakeDraftEdit(m_draft, row, edited);
				return;
			}
			const SavedEdit saved = SaveEdit(LoadPresets(), m_draft.rows[row].savedName, edited, "");
			ApplyGroupPresets(saved.presets, saved.renames);
			TakeSavedEdit(m_draft, row, edited);
		};
		if (!RunPresetEditor(GetAncestor(m_hWnd, GA_ROOT), std::move(request))) return;
		UpdateUsers();
		m_list.ReloadItem(row);
		FitNameColumn();
		ShowChoices();
		m_callback->on_state_changed();
	}

	// A copy of another preset keeps fields that are easy to miss, such as a cover text that starts a new cover on
	// every artist. This one starts plain.
	void OnAddNew(UINT, int, CWindow) {
		AddPreset(PlainGroupPreset());
	}

	// A copy of the selected preset, because most presets differ from another in one field.
	void OnAddCopy(UINT, int, CWindow) {
		const int selected = SelectedIndex();
		AddPreset(selected >= 0 ? m_draft.rows[selected].preset : PlainGroupPreset());
	}

	// The new preset opens in the editor, and only its OK adds it: below the selected one, saved at once.
	void AddPreset(GroupPreset preset) {
		preset.name = UnusedName();
		const int selected = SelectedIndex();
		const size_t at = selected >= 0 ? static_cast<size_t>(selected) + 1 : m_draft.rows.size();
		const std::string after = selected >= 0 ? m_draft.rows[selected].savedName : std::string();
		PresetEditorRequest request{ preset, "", NameChecker(std::nullopt), {} };
		request.save = [this, at, after](const GroupPreset& added) {
			if (!EditorSavesAtOnce(m_draft)) {
				InsertDraftRow(m_draft, at, added);
				return;
			}
			const SavedEdit saved = SaveEdit(LoadPresets(), "", added, after);
			ApplyGroupPresets(saved.presets, saved.renames);
			InsertSavedRow(m_draft, at, added);
		};
		if (!RunPresetEditor(GetAncestor(m_hWnd, GA_ROOT), std::move(request))) return;
		FillList();
		m_callback->on_state_changed();
	}

	std::function<std::string(const std::string&)> NameChecker(std::optional<size_t> row) {
		return [this, row](const std::string& name) -> std::string {
			switch (CheckEditedName(LoadPresets(), m_draft, row, name)) {
			case PresetNameProblem::Empty: return Tr("Every preset needs a name.");
			case PresetNameProblem::Duplicate: return Tr("Another preset has this name. Choose another name.");
			default: return {};
			}
		};
	}

	std::string UnusedName() const {
		for (int number = 1;; ++number) {
			const std::string base = Tr("New preset");
			const std::string candidate = number == 1 ? base : base + " " + std::to_string(number);
			if (CheckEditedName(LoadPresets(), m_draft, std::nullopt, candidate) == PresetNameProblem::None) return candidate;
		}
	}

	void OnDelete(UINT, int, CWindow) {
		const int index = SelectedIndex();
		if (index < 0 || m_draft.rows.size() <= 1) return;
		RemoveDraftRow(m_draft, static_cast<size_t>(index));
		FillList();
		ShowChoices();
		m_callback->on_state_changed();
	}

	const preferences_page_callback::ptr m_callback;
	PresetDraft m_draft;
	// One per row of the draft (UpdateUsers), and its Playlists text.
	std::vector<PresetUsers> m_users;
	std::vector<PresetUsersLine> m_userLines;
	// The cell of the one row whose text has a bold part.
	ActivePlaylistCell m_activeCell;
	bool m_editOnOpen = false;
	CListControlOwnerDataCells m_list;
	// The width the Name column was last given (FitNameColumn).
	uint32_t m_nameWidth = 0;
	// True while the page itself reloads the list, so its selection is not read back as the user's.
	bool m_fillingList = false;
	fb2k::CDarkModeHooks m_dark;
	DialogTexts m_texts;
};

class GroupsPage : public preferences_page_impl<GroupsDialog> {
public:
	const char* get_name() override { return Tr("Groups"); }
	GUID get_guid() override { return guid_groups_page; }
	GUID get_parent_guid() override { return guid_preferences_page; }
};

preferences_page_factory_t<GroupsPage> g_groups_page_factory;

} // namespace

GroupsDialog* GroupsDialog::s_open = nullptr;

void ReloadGroupsPage() {
	if (GroupsDialog::s_open) GroupsDialog::s_open->ReloadSaved();
}

void ShowGroupsPagePlaylists() {
	if (GroupsDialog::s_open) GroupsDialog::s_open->ShowPlaylists();
}

void TakeGroupsMenuChoice() {
	if (GroupsDialog::s_open) GroupsDialog::s_open->TakeMenuChoice();
}

void ShowGroupsPage(const std::string& selectPreset, bool editCover) {
	if (GroupsDialog::s_open) {
		ui_control::get()->show_preferences(guid_groups_page);
		if (GroupsDialog::s_open) GroupsDialog::s_open->SelectPreset(selectPreset, editCover);
		return;
	}
	g_presetToSelect = selectPreset;
	g_editOnOpen = editCover;
	ui_control::get()->show_preferences(guid_groups_page);
}
