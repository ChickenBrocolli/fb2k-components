#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "groups/group_preset.h"
#include "common/tab_lines.h"

// Standard library only, so the unit tests build without the foobar2000 SDK.

// Reads the lists that 0.12 and before kept apart from the presets (PresetLists in group_preset.h). They are never
// written, only read into the presets (preset_migration.h).

// One record per preset: its name, then its texts.
inline PresetLists ParsePresetLists(const std::string& text) {
	PresetLists lists;
	for (const std::vector<std::string>& fields : SplitFieldLines(text)) {
		if (fields.empty() || fields[0].empty()) continue;
		lists.push_back({ fields[0], { fields.begin() + 1, fields.end() } });
	}
	return lists;
}
