#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "groups/group_preset.h"
#include "common/tab_lines.h"

// Standard library only, so the unit tests build without the foobar2000 SDK.

// A list of texts for each preset, by preset name: the info lines picked beside the cover, the label patterns whose
// tracks and length are hidden. Kept apart from the presets, so a preset list saved by an older version reads the same.
using PresetLists = std::vector<std::pair<std::string, std::vector<std::string>>>;

inline std::optional<std::vector<std::string>> ListOfPreset(const PresetLists& lists, const std::string& presetName) {
	for (const auto& entry : lists) {
		if (SamePresetName(entry.first, presetName)) return entry.second;
	}
	return std::nullopt;
}

// Sets the list of a preset, or with no list given drops it. A preset without a list keeps the default: for the info
// lines its cover pattern, for the label summaries every label shown.
inline void SetListOfPreset(PresetLists& lists, const std::string& presetName, const std::optional<std::vector<std::string>>& list) {
	for (auto entry = lists.begin(); entry != lists.end(); ++entry) {
		if (!SamePresetName(entry->first, presetName)) continue;
		if (list) entry->second = *list;
		else lists.erase(entry);
		return;
	}
	if (list) lists.push_back({ presetName, *list });
}

// Follows renamed presets (old name, new name) and forgets presets that are gone.
inline PresetLists ListsAfterPresetChange(const PresetLists& lists, const std::vector<GroupPreset>& presets,
	const std::vector<std::pair<std::string, std::string>>& renames) {
	PresetLists kept;
	for (const auto& entry : lists) {
		std::string name = entry.first;
		for (const auto& rename : renames) {
			if (SamePresetName(name, rename.first)) {
				name = rename.second;
				break;
			}
		}
		for (const GroupPreset& preset : presets) {
			if (SamePresetName(preset.name, name)) {
				kept.push_back({ preset.name, entry.second });
				break;
			}
		}
	}
	return kept;
}

// One record per preset: its name, then its texts.
inline std::string SerializePresetLists(const PresetLists& lists) {
	std::string out;
	for (const auto& entry : lists) {
		std::vector<std::string> fields = { entry.first };
		fields.insert(fields.end(), entry.second.begin(), entry.second.end());
		out += JoinFieldLine(fields);
	}
	return out;
}

inline PresetLists ParsePresetLists(const std::string& text) {
	PresetLists lists;
	for (const std::vector<std::string>& fields : SplitFieldLines(text)) {
		if (fields.empty() || fields[0].empty()) continue;
		lists.push_back({ fields[0], { fields.begin() + 1, fields.end() } });
	}
	return lists;
}
