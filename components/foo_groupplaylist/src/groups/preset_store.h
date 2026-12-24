#pragma once

#include "groups/group_preset.h"
#include "groups/preset_lists.h"

// Group presets are shared by every panel and kept in the foobar2000 configuration.
// The loaded list always has at least one preset. Settings of older versions (oldRightEnds, from OldRightEndsOf in
// view/, and the info popup's choices) move into the presets on the first load, which then saves them
// (ReadSavedPresets).
std::vector<GroupPreset> LoadGroupPresets(OldRightEnds oldRightEnds);
void SaveGroupPresets(const std::vector<GroupPreset>& presets);

// The default preset last set for every panel ("Set as default" on the Groups page), which a new panel starts with. Each
// panel saves its own default with its settings. In a list without it, the first preset.
size_t FindDefaultGroupPreset(const std::vector<GroupPreset>& presets);
void SaveDefaultGroupPreset(const std::string& name);
// For a list that replaces the saved one: the default becomes the preset the panels take for it (PresetIndexNow). The
// list has at least one preset.
void UpdateDefaultGroupPreset(const std::vector<GroupPreset>& presets, const std::vector<std::pair<std::string, std::string>>& renames);
