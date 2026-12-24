#pragma once

#include <string>
#include <string_view>

#include "groups/group_keys.h"
#include "groups/group_values.h"
#include "language/ui_language.h"

// Gives the fields of a whole group (group_values.h): the values set, or without them the placeholder that the keys
// hold while the tracks are grouped. Used by the panel and by the preset editor's preview.
class GroupValueHook : public titleformat_hook {
public:
	explicit GroupValueHook(const GroupValues* values = nullptr) : m_values(values) {}

	void SetValues(const GroupValues* values) { m_values = values; }

	bool process_field(titleformat_text_out* out, const char* name, t_size nameLength, bool& found) override {
		const std::optional<GroupField> field = GroupFieldOfName(std::string_view(name, nameLength));
		if (!field) return false;
		const std::string text = m_values ? GroupFieldText(*field, *m_values, &TrackCount) : std::string(kGroupValuePlaceholder);
		found = !text.empty();
		if (found) out->write(titleformat_inputtypes::meta, text.c_str(), text.size());
		return true;
	}
	bool process_function(titleformat_text_out*, const char*, t_size, titleformat_hook_function_params*, bool&) override {
		return false;
	}

private:
	const GroupValues* m_values;
};

// For block keys: the placeholder for the fields of a whole group, and the fields that never split a cover block read
// as missing (IsLeftOutOfBlockKeys).
class BlockKeyHook : public GroupValueHook {
public:
	bool process_field(titleformat_text_out* out, const char* name, t_size nameLength, bool& found) override {
		if (!IsLeftOutOfBlockKeys(std::string_view(name, nameLength))) return GroupValueHook::process_field(out, name, nameLength, found);
		found = false;
		return true;
	}
};
