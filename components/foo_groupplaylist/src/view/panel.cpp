#include "stdafx.h"

#include <helpers/atl-misc.h>
#include <helpers/DarkMode.h>
#include <helpers/CListControlFb2kColors.h>
#include <libPPUI/win32_op.h>

#include "view/panels.h"
#include "view/playlist_view.h"
#include "settings/preferences_pages.h"
#include "view/track_menu.h"
#include "language/ui_language.h"

namespace {

constexpr GUID guid_group_view_element = { 0x64e512d6, 0xdb5a, 0x4d3e, { 0x89, 0x34, 0x5f, 0xc7, 0x6f, 0x2e, 0x12, 0xa4 } };

typedef CListControlFb2kColorsUIElem<PlaylistView> ThemedPlaylistView;

class GroupViewWindow : public ui_element_instance, public ThemedPlaylistView {
public:
	GroupViewWindow(ui_element_config::ptr config, ui_element_instance_callback_ptr callback)
		: ThemedPlaylistView(callback) {
		set_configuration(config);
	}

	void initialize_window(HWND parent) {
		WIN32_OP(Create(parent) != NULL);
		ApplyHostFont();
		AttachToPlaylist();
	}

	BEGIN_MSG_MAP_EX(GroupViewWindow)
		MSG_WM_CONTEXTMENU(OnContextMenu)
		CHAIN_MSG_MAP(ThemedPlaylistView)
	END_MSG_MAP()

	// The saved settings of one panel, one part added per version (ConfigVersion).
	// A panel never configured has no data and keeps the defaults, so a new panel fits its columns to its width.
	// A panel saved before version 4 keeps the widths its user set, so it starts with that off.
	void set_configuration(ui_element_config::ptr config) override {
		SettleRatingStorage(WasSavedBefore(config));
		try {
			::ui_element_config_parser parser(config);
			t_uint32 version = 0;
			parser >> version;
			if (version < kPresetNameVersion || version > kConfigVersion) return;
			if (version < kAutoSizeVersion) SetAutoSizeColumns(false);
			pfc::string8 presetName;
			parser >> presetName;
			SetDefaultPreset(presetName);
			if (version < kColumnsVersion) return;

			// The cover width is read past: the cover column is as wide as the album art (CoverColumnWidthAt96Dpi).
			ColumnLayout layout;
			float coverWidth = 0;
			t_uint32 columnCount = 0;
			parser >> coverWidth >> layout.infoWidth.value >> columnCount;
			for (t_uint32 index = 0; index < columnCount; ++index) {
				pfc::string8 name;
				float width = 0;
				parser >> name >> width;
				layout.columns.push_back({ name.c_str(), width });
			}
			SetColumnLayout(layout);
			if (version < kUngroupedVersion) return;

			t_uint8 ungrouped = 0;
			parser >> ungrouped;
			if (ungrouped != 0) SetDefaultUngrouped();
			if (version < kAutoSizeVersion) return;

			t_uint8 autoSize = 0;
			parser >> autoSize;
			SetAutoSizeColumns(autoSize != 0);
			if (version < kPlacesVersion) return;

			t_uint32 coverPlace = 0, infoPlace = 1;
			parser >> coverPlace >> infoPlace;
			ColumnLayout placed = GetColumnLayout();
			placed.places = { coverPlace, infoPlace };
			SetColumnLayout(placed);
		} catch (exception_io_data const&) {
		}
	}

	// Whether the configuration was saved by a panel, rather than being a new panel's empty one.
	static bool WasSavedBefore(ui_element_config::ptr config) {
		try {
			::ui_element_config_parser parser(config);
			t_uint32 version = 0;
			parser >> version;
			return version >= kPresetNameVersion && version <= kConfigVersion;
		} catch (...) {
			return false;
		}
	}

	ui_element_config::ptr get_configuration() override {
		const ColumnLayout layout = GetColumnLayout();
		ui_element_config_builder builder;
		builder << kConfigVersion;
		// write_string is spelled out because "builder << const char*" picks the bool overload
		// and stores one byte in place of the text.
		builder.write_string(Presets()[DefaultGrouping().preset].name.c_str());
		// Older versions read a cover width here and size the cover column by it, so it is the saved album art's.
		builder << static_cast<float>(CoverColumnWidth(LoadViewSettings().coverSize)) << layout.infoWidth.value << static_cast<t_uint32>(layout.columns.size());
		for (const ColumnLayout::Column& column : layout.columns) {
			builder.write_string(column.name.c_str());
			builder << column.width.value;
		}
		builder << static_cast<t_uint8>(DefaultGrouping().ungrouped ? 1 : 0);
		builder << static_cast<t_uint8>(IsAutoSizeColumns() ? 1 : 0);
		builder << static_cast<t_uint32>(layout.places.cover) << static_cast<t_uint32>(layout.places.info);
		return builder.finish(g_get_guid());
	}

	void notify(const GUID& what, t_size, const void*, t_size) override {
		if (what == ui_element_notify_colors_changed) {
			ui_colors_changed();
		} else if (what == ui_element_notify_font_changed) {
			ApplyHostFont();
		}
	}

	static GUID g_get_guid() { return guid_group_view_element; }
	static GUID g_get_subclass() { return ui_element_subclass_playlist_renderers; }
	static void g_get_name(pfc::string_base& out) { out = "GroupPlaylist"; }
	static const char* g_get_description() { return Tr("Playlist view with grouping and covers."); }
	static ui_element_config::ptr g_get_default_configuration() {
		return ui_element_config::g_create_empty(g_get_guid());
	}

private:
	void ApplyHostFont() { SetHostFont(m_callback->query_font_ex(ui_font_playlists)); }

	// In layout editing mode the host owns the right-click menu, so the message goes up unhandled.
	void OnContextMenu(CWindow clicked, CPoint screenPoint) {
		if (m_callback->is_edit_mode_enabled()) {
			SetMsgHandled(FALSE);
		} else if (clicked == GetHeaderCtrl()) {
			RunHeaderMenu(screenPoint);
		} else if (clicked == m_hWnd && GetContextMenuPoint2(screenPoint)) {
			CPoint clientPoint = screenPoint;
			ScreenToClient(&clientPoint);
			// The whole cover column, so a block without a cover still offers Reload cover.
			const PanelPart part = PartAt(clientPoint);
			if (IsCoverColumn(part)) RunCoverMenu(screenPoint, BlockOf(part));
			else if (part.kind == PanelPartKind::InfoColumn) EditShownPresetCover();
			else RunTrackMenuAt(screenPoint);
		} else {
			SetMsgHandled(FALSE);
		}
	}

	// Opens the editor of the preset the panel shows, at its Cover part. A preset not saved yet (the Groups page's choice)
	// has none to open.
	void EditShownPresetCover() {
		if (const std::optional<size_t> shown = ShownPresetIndex()) ShowGroupsPage(Presets()[*shown].name, true);
	}

	// A right click on a group header focuses the group, not a track, so Play starts the group as a double click does.
	// A right click on the pinned header selects its group without moving the focus, which would scroll the list,
	// so Play starts at the first selected track when the focused one is not among them.
	t_size ItemToPlay() const {
		const size_t group = GetGroupFocus2();
		if (group != SIZE_MAX) return group;
		const t_size focus = GetFocusItem();
		if (focus < GetItemCount() && IsItemSelected(focus)) return focus;
		const t_size first = GetFirstSelected();
		return first != SIZE_MAX ? first : focus;
	}

	void RunTrackMenuAt(CPoint screenPoint) {
		const t_size play = ItemToPlay();
		switch (RunTrackMenu(m_hWnd, screenPoint, play < GetItemCount())) {
		case TrackMenuCommand::Play: if (play < GetItemCount()) ExecuteDefaultAction(play); break;
		case TrackMenuCommand::Cut: CopySelection(); RequestRemoveSelection(); break;
		case TrackMenuCommand::Copy: CopySelection(); break;
		case TrackMenuCommand::Paste: PasteClipboard(); break;
		case TrackMenuCommand::None: break;
		}
	}

	void RunCoverMenu(CPoint screenPoint, size_t block) {
		enum : UINT { kReloadCommand = 1, kReloadAllCommand, kOpenFolderCommand };
		CMenu menu;
		menu.CreatePopupMenu();
		menu.AppendMenu(MF_STRING, kReloadCommand, TrW("Reload cover").c_str());
		menu.AppendMenu(MF_STRING, kReloadAllCommand, TrW("Reload all covers\tF5").c_str());
		menu.AppendMenu(MF_STRING, kOpenFolderCommand, TrW("Open containing folder").c_str());
		const UINT command = static_cast<UINT>(menu.TrackPopupMenu(TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, screenPoint.x, screenPoint.y, m_hWnd));
		if (command == kReloadCommand) {
			ReloadCover(block);
		} else if (command == kReloadAllCommand) {
			ReloadAllCovers();
		} else if (command == kOpenFolderCommand) {
			OpenCoverFolder(block);
		}
	}

	void RunHeaderMenu(CPoint screenPoint) {
		enum : UINT { kFirstPresetCommand = 1, kFirstColumnCommand = 1000, kCustomColumnsCommand = 5000, kEditPresetsCommand = 5001,
			kSmoothScrollCommand = 5002, kPinHeadersCommand = 5003, kSortByPresetCommand = 5005, kNoGroupingCommand = 5006, kAutoSizeCommand = 5007,
			kEditScrollingCommand = 5008, kCustomScrollCommand = 5009, kDragColumnsCommand = 5010,
			kLockWidthCommand = 5012, kDefaultGroupingCommand = 5013, kUseDefaultColumnsCommand = 5014, kColumnsAsDefaultCommand = 5015,
			kFirstScrollPresetCommand = 6000 };
		const auto wide = [](const std::string& text) { return pfc::stringcvt::string_os_from_utf8(text.c_str()); };

		CMenu columns;
		columns.CreatePopupMenu();
		// The columns in the order of the Columns page, where the user arranges them and picks which are listed.
		const std::vector<ColumnDef>& defs = ColumnDefs();
		bool anyListed = false;
		for (size_t index = 0; index < defs.size(); ++index) {
			// A column unticked on the Columns page stays listed while this panel shows it, so it can be hidden again.
			const bool shown = IsColumnShown(defs[index].name);
			if (!defs[index].showInMenu && !shown) continue;
			anyListed = true;
			const UINT flags = MF_STRING | (shown ? MF_CHECKED : 0);
			columns.AppendMenu(flags, kFirstColumnCommand + static_cast<UINT>(index), wide(ColumnTitle(defs[index])));
		}
		if (anyListed) columns.AppendMenu(MF_SEPARATOR);
		columns.AppendMenu(MF_STRING, kCustomColumnsCommand, TrW("Customize...").c_str());
		// Auto-size belongs to this panel, like its columns; dragging to every panel. "Show column headers" is on the
		// Preferences page alone: this menu opens from the titles, so it could not bring them back.
		const ViewSettings settings = LoadViewSettings();
		columns.AppendMenu(MF_SEPARATOR);
		columns.AppendMenu(MF_STRING | (IsAutoSizeColumns() ? MF_CHECKED : 0), kAutoSizeCommand, TrW("Auto-size columns").c_str());
		columns.AppendMenu(MF_STRING | (settings.dragColumns ? MF_CHECKED : 0), kDragColumnsCommand, TrW("Drag to reorder columns").c_str());
		// With columns per playlist, the panel's columns are the default that playlists without their own show.
		if (settings.columnsPerPlaylist) {
			columns.AppendMenu(MF_SEPARATOR);
			columns.AppendMenu(MF_STRING | (HasOwnColumns() ? 0 : MF_GRAYED), kUseDefaultColumnsCommand, TrW("Use default columns").c_str());
			columns.AppendMenu(MF_STRING | (ShowsDefaultColumns() ? MF_GRAYED : 0), kColumnsAsDefaultCommand, TrW("Set current as default").c_str());
		}

		CMenu groups;
		groups.CreatePopupMenu();
		// With a preset per playlist, "Default (name)" comes first: the playlists with no preset of their own show it.
		// One item is ticked: the default, or what the playlist picked for itself.
		const bool followsDefault = settings.presetPerPlaylist && FollowsDefault();
		if (settings.presetPerPlaylist) {
			const std::string defaultName = DefaultGrouping().ungrouped ? Tr("None") : Presets()[DefaultGrouping().preset].name;
			groups.AppendMenu(MF_STRING | (followsDefault ? MF_CHECKED : 0), kDefaultGroupingCommand,
				wide(std::string(Tr("Default")) + " (" + defaultName + ")"));
		}
		// "None" shows the playlist as a plain list.
		const std::optional<size_t> shown = followsDefault ? std::nullopt : ShownPresetIndex();
		groups.AppendMenu(MF_STRING | (followsDefault || ShowsGroups() ? 0 : MF_CHECKED), kNoGroupingCommand, TrW("None").c_str());
		groups.AppendMenu(MF_SEPARATOR);
		for (size_t index = 0; index < Presets().size(); ++index) {
			const UINT flags = MF_STRING | (shown == index ? MF_CHECKED : 0);
			groups.AppendMenu(flags, kFirstPresetCommand + static_cast<UINT>(index), wide(Presets()[index].name));
		}
		groups.AppendMenu(MF_SEPARATOR);
		groups.AppendMenu(MF_STRING | (ShowsGroups() ? 0 : MF_GRAYED), kSortByPresetCommand, TrW("Sort playlist by this preset").c_str());
		groups.AppendMenu(MF_STRING, kEditPresetsCommand, TrW("Customize...").c_str());

		// The Scrolling page as a menu: its two tick boxes, then the presets as one choice, marked with a dot. Numbers
		// changed on the Scrolling page belong to no preset: they are listed last, as "Custom (unsaved)", so it shows that
		// picking a preset leaves them behind. With smooth scrolling off the choice still shows, greyed.
		const std::vector<ScrollPreset> scrollPresets = AllScrollPresets(LoadUserScrollPresets());
		const bool customScroll = IsCustomScroll(scrollPresets, LoadScrollPresetName(), LoadInertiaParams());
		const std::optional<size_t> scrollPreset = customScroll ? std::nullopt : FindScrollPreset(scrollPresets, LoadScrollPresetName());
		const size_t builtInCount = BuiltInScrollPresets().size();
		CMenu scrolling;
		scrolling.CreatePopupMenu();
		scrolling.AppendMenu(MF_STRING | (settings.pinHeaders ? MF_CHECKED : 0), kPinHeadersCommand, TrW("Pin group headers").c_str());
		scrolling.AppendMenu(MF_STRING | (settings.smoothScroll ? MF_CHECKED : 0), kSmoothScrollCommand, TrW("Smooth scrolling").c_str());
		scrolling.AppendMenu(MF_SEPARATOR);
		const auto appendChoice = [&](UINT command, std::wstring name, bool chosen) {
			MENUITEMINFOW item = { sizeof(item) };
			item.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_STRING;
			item.fType = MFT_RADIOCHECK;
			item.fState = (chosen ? MFS_CHECKED : 0) | (settings.smoothScroll ? 0 : MFS_GRAYED);
			item.wID = command;
			item.dwTypeData = name.data();
			scrolling.InsertMenuItem(static_cast<UINT>(scrolling.GetMenuItemCount()), TRUE, &item);
		};
		for (size_t index = 0; index < scrollPresets.size(); ++index) {
			const ScrollPreset& preset = scrollPresets[index];
			const std::string name = index < builtInCount ? Tr(preset.name.c_str()) : preset.name;
			appendChoice(kFirstScrollPresetCommand + static_cast<UINT>(index), std::wstring(wide(name).get_ptr()), scrollPreset == index);
		}
		if (customScroll) appendChoice(kCustomScrollCommand, TrW("Custom (unsaved)"), true);
		scrolling.AppendMenu(MF_STRING, kEditScrollingCommand, TrW("Customize...").c_str());

		CMenu menu;
		menu.CreatePopupMenu();
		// For the column whose title was clicked. With the columns not filling the panel every width stays anyway, and
		// stars and a heart are always kept whole.
		const std::optional<size_t> clickedColumn = TrackColumnAt(screenPoint);
		if (clickedColumn) {
			const bool always = IsAlwaysWidthLocked(*clickedColumn);
			const UINT flags = MF_STRING | (IsWidthLocked(*clickedColumn) ? MF_CHECKED : 0) | (always || !IsAutoSizeColumns() ? MF_GRAYED : 0);
			menu.AppendMenu(flags, kLockWidthCommand, TrW("Keep width").c_str());
			menu.AppendMenu(MF_SEPARATOR);
		}
		// The three submenus carry the names of the three settings pages.
		menu.AppendMenu(MF_POPUP, columns.Detach(), TrW("Columns").c_str());
		menu.AppendMenu(MF_POPUP, groups.Detach(), TrW("Groups").c_str());
		menu.AppendMenu(MF_POPUP, scrolling.Detach(), TrW("Scrolling").c_str());

		const UINT command = static_cast<UINT>(menu.TrackPopupMenu(TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, screenPoint.x, screenPoint.y, m_hWnd));
		if (command == kCustomColumnsCommand) {
			ShowColumnsPage();
		} else if (command == kSortByPresetCommand) {
			SortByActivePreset();
		} else if (command == kEditPresetsCommand) {
			ShowGroupsPage(Presets()[ActivePreset()].name);
		} else if (command == kNoGroupingCommand) {
			ChooseUngrouped();
		} else if (command == kDefaultGroupingCommand) {
			ChooseDefault();
		} else if (command == kUseDefaultColumnsCommand) {
			UseDefaultColumns();
		} else if (command == kColumnsAsDefaultCommand) {
			SetColumnsAsDefault();
		} else if (command == kAutoSizeCommand) {
			SetAutoSizeColumns(!IsAutoSizeColumns());
		} else if (command == kLockWidthCommand) {
			if (clickedColumn) LockColumnWidth(*clickedColumn, !IsWidthLocked(*clickedColumn));
		} else if (command == kEditScrollingCommand) {
			ShowScrollingPage();
		} else if (command == kCustomScrollCommand) {
			// Already the numbers in use: the line only shows that they belong to no preset.
		} else if (command == kSmoothScrollCommand || command == kPinHeadersCommand || command == kDragColumnsCommand) {
			ViewSettings changed = settings;
			if (command == kSmoothScrollCommand) changed.smoothScroll = !changed.smoothScroll;
			else if (command == kPinHeadersCommand) changed.pinHeaders = !changed.pinHeaders;
			else changed.dragColumns = !changed.dragColumns;
			ApplyViewSettings(changed);
		} else if (command >= kFirstScrollPresetCommand) {
			PickScrollPreset(scrollPresets[command - kFirstScrollPresetCommand], settings);
		} else if (command >= kFirstColumnCommand) {
			ToggleColumn(defs[command - kFirstColumnCommand].name);
		} else if (command >= kFirstPresetCommand) {
			ChoosePreset(command - kFirstPresetCommand);
		}
	}

	// Saved and used at once, as if picked on the Scrolling page and applied. Also turns smooth scrolling on.
	static void PickScrollPreset(const ScrollPreset& preset, const ViewSettings& settings) {
		SaveInertiaParams(preset.params);
		SaveScrollPresetName(preset.name);
		SetLiveInertiaParams(preset.params);
		if (!settings.smoothScroll) {
			ViewSettings changed = settings;
			changed.smoothScroll = true;
			ApplyViewSettings(changed);
		} else {
			PanelSettingsChanged();
		}
	}

	// The versions of the saved settings, each named after the part it added. The numbers are saved.
	enum ConfigVersion : t_uint32 {
		kPresetNameVersion = 1,  // the name of the active group preset
		kColumnsVersion = 2,  // the column layout
		kUngroupedVersion = 3,  // whether the panel shows no groups ("None")
		kAutoSizeVersion = 4,  // whether the columns fill the panel ("Auto-size columns")
		kPlacesVersion = 5,  // where the cover and info columns sit
	};
	static constexpr t_uint32 kConfigVersion = kPlacesVersion;
};

class GroupViewElement : public ui_element_impl<GroupViewWindow> {};

service_factory_single_t<GroupViewElement> g_group_view_element_factory;

} // namespace
