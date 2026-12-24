#include "stdafx.h"

#include "view/panels.h"
#include "view/playlist_view_internal.h"

namespace {

// Every playlist that had a renamed preset chosen for it keeps it under the new name, not only the active one.
void RenamePlaylistPresets(const std::vector<std::pair<std::string, std::string>>& renames) {
	if (renames.empty()) return;
	auto playlists = playlist_manager::get();
	for (t_size playlist = 0; playlist < playlists->get_playlist_count(); ++playlist) {
		const std::optional<std::string> name = PickedPreset(playlist);
		if (!name) continue;
		if (const std::string now = PresetNameNow(*name, renames); now != *name) SetPlaylistPreset(playlist, now);
	}
}

} // namespace

void ApplyRatingStorage(RatingStorage ratings, LikeStorage likes) {
	SetStorageChoices(ratings, likes);
	for (PlaylistView* view : LiveViews()) view->RebuildShownColumns();
}

// An open Preferences page takes what a panel changed (PanelSettingsChanged), so its Apply keeps it,
// and the panels go on showing the page's unapplied edits on top of the new settings.
void ApplyViewSettings(const ViewSettings& settings) {
	SaveViewSettings(settings);
	PanelSettingsChanged();
	ShowPreferencesPreview();
}

void ShowViewSettings(const ViewSettings& settings, PreviewChange change) {
	const bool columnsPerPlaylistSaved = LoadViewSettings().columnsPerPlaylist;
	for (PlaylistView* view : LiveViews()) view->TakeViewSettings(settings, change, columnsPerPlaylistSaved);
}

// A drag of the cover column or Ctrl with the wheel changes the cover size and nothing else.
void ApplyCoverSize(int size) {
	ViewSettings settings = LoadViewSettings();
	settings.coverSize = size;
	SaveViewSettings(settings);
	PanelSettingsChanged();
	ShowPreferencesPreview(PreviewChange::CoverSizeOnly);
}

void ApplyCustomColumns(const std::vector<ColumnDef>& customDefs, const std::vector<std::pair<std::string, std::string>>& renames) {
	SaveCustomColumnDefs(customDefs);
	// A renamed column stays locked; a deleted one leaves the list, so a new column of its name starts unlocked.
	std::vector<std::string> locked;
	const std::vector<ColumnDef> defs = SavedColumnDefs();
	for (const std::string& saved : LoadWidthLockedColumns()) {
		const std::string name = ColumnNameNow(saved, renames);
		const bool known = std::any_of(defs.begin(), defs.end(), [&](const ColumnDef& def) { return def.name == name; });
		if (known && std::find(locked.begin(), locked.end(), name) == locked.end()) locked.push_back(name);
	}
	SaveWidthLockedColumns(locked);
	PlaylistView::RenamePlaylistColumns(renames);
	for (PlaylistView* view : LiveViews()) view->OnCustomColumnsChanged(renames);
}

std::vector<GroupPreset> LoadPresets(const ViewSettings& settings) {
	return LoadGroupPresets(OldRightEndsOf(settings));
}

OldRightEnds OldRightEndsOf(const ViewSettings& settings) {
	return { ShowsHeaderSummary(settings.showTrackSummary, settings.trackSummaryPlace), ShowsLabelSummary(settings.showTrackSummary, settings.trackSummaryPlace) };
}

void ApplyGroupPresets(const std::vector<GroupPreset>& presets, const std::vector<std::pair<std::string, std::string>>& renames) {
	SaveGroupPresets(presets);
	UpdateDefaultGroupPreset(presets, renames);
	RenamePlaylistPresets(renames);
	for (PlaylistView* view : LiveViews()) view->OnGroupPresetsChanged(renames);
}

std::optional<std::string> DefaultPresetInUse() {
	if (LiveViews().empty()) {
		const std::vector<GroupPreset> presets = LoadPresets();
		return presets[FindDefaultGroupPreset(presets)].name;
	}
	std::optional<std::string> inUse;
	for (const PlaylistView* view : LiveViews()) {
		if (view->DefaultGrouping().ungrouped) return std::nullopt;
		const std::string& name = view->Presets()[view->DefaultGrouping().preset].name;
		if (inUse && !SamePresetName(*inUse, name)) return std::nullopt;
		inUse = name;
	}
	return inUse;
}

void ShowGroupsPageChoices(std::vector<ChoicePreview> choices) {
	GroupsPageChoices() = std::move(choices);
	for (PlaylistView* view : LiveViews()) view->ShowPageChoice();
}

void UseDefaultPreset(const std::string& name) {
	SaveDefaultGroupPreset(name);
	for (PlaylistView* view : LiveViews()) view->SetDefaultPreset(name.c_str());
}

void UsePresetForActivePlaylist(const std::string& name) {
	const std::vector<PlaylistView*>& views = LiveViews();
	for (PlaylistView* view : views) {
		if (const std::optional<size_t> index = FindPresetByName(view->Presets(), name)) view->ChoosePreset(*index);
	}
	if (!views.empty() || !LoadViewSettings().presetPerPlaylist) return;
	const t_size playlist = playlist_manager::get()->get_active_playlist();
	if (playlist != pfc_infinite) SetPlaylistPreset(playlist, name);
}

std::optional<std::string> PickedPreset(t_size playlist) {
	pfc::array_t<t_uint8> data;
	if (!playlist_manager_v2::get()->playlist_get_property(playlist, guid_playlist_preset, data)) return std::nullopt;
	return std::string(reinterpret_cast<const char*>(data.get_ptr()), data.get_size());
}

void SetPlaylistPreset(t_size playlist, const std::string& name) {
	pfc::array_t<t_uint8> data;
	data.set_data_fromptr(reinterpret_cast<const t_uint8*>(name.data()), name.size());
	playlist_manager_v2::get()->playlist_set_property(playlist, guid_playlist_preset, data);
}

std::vector<PlaylistGrouping> PlaylistGroupings() {
	auto playlists = playlist_manager::get();
	std::vector<PlaylistGrouping> groupings;
	for (t_size playlist = 0; playlist < playlists->get_playlist_count(); ++playlist) {
		pfc::string8 name;
		playlists->playlist_get_name(playlist, name);
		groupings.push_back({ name.c_str(), PickedPreset(playlist) });
	}
	return groupings;
}

void PanelFonts(LOGFONTW& track, LOGFONTW& header) {
	if (!LiveViews().empty() && LiveViews().front()->ReadFonts(track, header)) return;
	const ViewSettings settings = LoadViewSettings();
	CClientDC screen(nullptr);
	const int dpi = screen.GetDeviceCaps(LOGPIXELSY);
	track = FontAtDpi(settings.trackFont, dpi);
	if (!settings.customTrackFont) {
		// The playlist font of the Default UI, which it hands a panel (ui_font_playlists).
		const auto config = ui_config_manager::tryGet();
		const HFONT host = config.is_valid() ? config->query_font(ui_font_playlists) : nullptr;
		if (host) ::GetObjectW(host, sizeof(track), &track);
	}
	if (settings.customHeaderFont) {
		header = FontAtDpi(settings.headerFont, dpi);
		return;
	}
	// The list control's header font: the track font, a quarter larger (CListControl::GroupHeaderFontScale).
	header = track;
	header.lfHeight = static_cast<LONG>(std::lround(track.lfHeight * 1.25));
}
