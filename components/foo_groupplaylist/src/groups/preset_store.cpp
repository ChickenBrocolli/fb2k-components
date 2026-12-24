#include "stdafx.h"

#include "groups/preset_store.h"

#include "groups/preset_migration.h"

namespace {

// The list of 0.12 and before, in its old form, read when the new list was never saved. Like the other old settings
// below, it is never written, so going back to 0.12 finds it as it was.
constexpr GUID guid_old_group_presets = { 0x03488209, 0x0abc, 0x47e2, { 0x91, 0xde, 0x04, 0x17, 0xb8, 0xc9, 0x3d, 0x55 } };
constexpr GUID guid_group_presets = { 0x6f2a9c41, 0x3d58, 0x4b7e, { 0xa1, 0x0c, 0x5e, 0x92, 0x74, 0xd3, 0x8b, 0x60 } };

cfg_string cfg_oldGroupPresets(guid_old_group_presets, "");
cfg_string cfg_groupPresets(guid_group_presets, "");

constexpr GUID guid_default_group_preset = { 0xbacddee7, 0xf23d, 0x4d6c, { 0xac, 0x7f, 0xbd, 0x2f, 0xca, 0xa4, 0xad, 0xa0 } };
cfg_string cfg_defaultGroupPreset(guid_default_group_preset, kDefaultGroupPresetName);

// The info lines picked for each preset in the info popup of 0.12 and before (info_lines.h), folded into the presets by
// the first load.
constexpr GUID guid_info_lines = { 0x9e569fa9, 0xd36d, 0x4157, { 0xa3, 0xb2, 0xcf, 0x80, 0x6d, 0xe9, 0x62, 0x5a } };
constexpr GUID guid_info_lines_folded = { 0x1840272e, 0x5480, 0x4945, { 0xbd, 0x90, 0x10, 0x13, 0x7b, 0x0a, 0x1c, 0xfc } };

cfg_string cfg_infoLines(guid_info_lines, "");
cfg_bool cfg_infoLinesFolded(guid_info_lines_folded, false);

// For each preset saved by 0.12 and before, the label patterns whose rows show no right end (OldRightEnds).
constexpr GUID guid_hidden_label_summaries = { 0x5b0f3d2e, 0x7c41, 0x4a8e, { 0x9d, 0x26, 0x31, 0xe4, 0x0b, 0x7a, 0xc5, 0x18 } };

cfg_string cfg_hiddenLabelSummaries(guid_hidden_label_summaries, "");

} // namespace

std::vector<GroupPreset> LoadGroupPresets(OldRightEnds oldRightEnds) {
	oldRightEnds.hiddenLabels = ParsePresetLists(cfg_hiddenLabelSummaries.get().c_str());
	ReadPresets read = ReadSavedPresets(cfg_groupPresets.get().c_str(), cfg_oldGroupPresets.get().c_str(),
		ParsePresetLists(cfg_infoLines.get().c_str()), oldRightEnds, !cfg_infoLinesFolded.get());
	if (read.changed) SaveGroupPresets(read.presets);
	cfg_infoLinesFolded = true;
	return std::move(read.presets);
}

void SaveGroupPresets(const std::vector<GroupPreset>& presets) {
	cfg_groupPresets = SerializePresets(presets).c_str();
}

size_t FindDefaultGroupPreset(const std::vector<GroupPreset>& presets) {
	return FindPresetByName(presets, cfg_defaultGroupPreset.get().c_str()).value_or(0);
}

void SaveDefaultGroupPreset(const std::string& name) {
	cfg_defaultGroupPreset = name.c_str();
}

void UpdateDefaultGroupPreset(const std::vector<GroupPreset>& presets, const std::vector<std::pair<std::string, std::string>>& renames) {
	SaveDefaultGroupPreset(presets[PresetIndexNow(presets, cfg_defaultGroupPreset.get().c_str(), renames)].name);
}
