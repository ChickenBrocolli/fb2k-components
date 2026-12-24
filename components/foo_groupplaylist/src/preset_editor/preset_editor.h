#pragma once

#include <functional>
#include <string>

#include "groups/group_preset.h"

// The window that edits one group preset, opened from the Groups page (Edit, Add new, Add copy).
// While it is open the editor's own preview shows the preset as it is edited; the panels change only when OK saves it
// through save. Cancel and closing leave the saved presets as they were. The page's own list waits for its Apply.
struct PresetEditorRequest {
	GroupPreset preset;
	// The name the preset was saved under, empty for a new one.
	std::string savedName;
	// The text that says why name cannot be used, or empty when it can.
	std::function<std::string(const std::string& name)> checkName;
	std::function<void(const GroupPreset& preset)> save;
	// Opens at the Cover part rather than the Header (a right-click on the text beside a cover).
	bool coverOpen = false;
};

// Modal over parent. True when the preset was saved.
bool RunPresetEditor(HWND parent, PresetEditorRequest request);
