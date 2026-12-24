#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "columns/column_def.h"
#include "groups/group_preset.h"
#include "groups/preset_draft.h"
#include "groups/preset_users.h"
#include "ratings/rating_store.h"
#include "settings/view_settings.h"

// What the Preferences pages and the preset editor ask of the panels: of all that are open, not of one. The panel itself
// is PlaylistView (playlist_view.h), which they do not need to know.

// Saves where ratings are kept and makes every panel read them from there.
void ApplyRatingStorage(RatingStorage ratings, LikeStorage likes);
// Saves the look set on the Preferences page and redraws every panel with it.
void ApplyViewSettings(const ViewSettings& settings);
// Redraws every panel with these settings without saving them, so the Scrolling page can show a change at once.
// ApplyViewSettings, or this with LoadViewSettings(), puts the saved ones back.
void ShowViewSettings(const ViewSettings& settings, PreviewChange change = PreviewChange::Any);
// Saves a new cover size and shows it in every panel.
void ApplyCoverSize(int size);

// Saves the shared custom columns and updates every panel. renames pairs an old name with its new name.
void ApplyCustomColumns(const std::vector<ColumnDef>& customDefs, const std::vector<std::pair<std::string, std::string>>& renames);

// The saved presets. Those from an older version, which hold no right ends, take them from the settings' track summary
// (OldRightEndsOf; LoadGroupPresets).
std::vector<GroupPreset> LoadPresets(const ViewSettings& settings = LoadViewSettings());
OldRightEnds OldRightEndsOf(const ViewSettings& settings);
// Saves the shared presets and updates every panel. renames pairs an old name with its new name.
void ApplyGroupPresets(const std::vector<GroupPreset>& presets, const std::vector<std::pair<std::string, std::string>>& renames);
// The panels' default preset, or without a panel the one a new panel takes (FindDefaultGroupPreset). None for "None"
// and for panels whose defaults differ.
std::optional<std::string> DefaultPresetInUse();
// Shows the Groups page's choices ("Use for this playlist", "Set as default") that are not applied yet. A panel shows
// the choice for the active playlist, or the chosen default when the playlist shows the default, over its own preset.
// Nothing is saved until Apply. An empty list ends it.
void ShowGroupsPageChoices(std::vector<ChoicePreview> choices);
// The Groups page's "Set as default": every panel's default, shown at once by the playlists that follow it, and the
// default a new panel starts with.
void UseDefaultPreset(const std::string& name);
// As if the preset were picked from the Groups menu of every panel: shown, and remembered for the active playlist
// when that setting is on.
void UsePresetForActivePlaylist(const std::string& name);
// Gives a playlist the preset its panels show it with, as if it had been picked from the Groups menu there.
// It counts only while "Remember a preset per playlist" is on; without a preset of that name the panel's stays.
void SetPlaylistPreset(t_size playlist, const std::string& name);
// Every playlist in order, with the preset picked for it.
std::vector<PlaylistGrouping> PlaylistGroupings();

// The fonts a panel draws tracks and group headers with, own fonts of the Preferences page included: those of the
// first panel, or without a panel the ones a panel would take. For the preset editor's preview.
void PanelFonts(LOGFONTW& track, LOGFONTW& header);
