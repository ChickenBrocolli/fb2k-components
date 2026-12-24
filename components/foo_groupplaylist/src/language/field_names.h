#pragma once

#include <string>
#include <string_view>

#include "language/ui_language.h"
#include "text/field_list.h"

// The names of the fields (field_list.h) in the current language.

// The menu's name of a field, such as "Album artist" for "album artist". A field the menu does not list is named by
// itself.
inline std::string FieldDisplayName(std::string_view field) {
	const field_list::FieldEntry* entry = field_list::EntryOfField(field);
	return entry ? std::string(Tr(entry->label)) : std::string(field);
}

// What a field gives, in one short line; empty for a field the menu does not list.
inline std::string FieldDescription(std::string_view field) {
	const field_list::FieldEntry* entry = field_list::EntryOfField(field);
	return entry ? std::string(Tr(entry->description)) : std::string();
}

// A field's name from the field menu, without the unit it has there: "Sample rate" for "samplerate". A field the menu
// does not name starts with a capital: "Label" for "label". The preset editor's chips and the names of the cover text
// lines named after their first field are these.
inline std::string ShortFieldName(std::string_view field) {
	std::string name = FieldDisplayName(field);
	const size_t unit = name.rfind(" (");
	if (unit != std::string::npos && name.back() == ')') name.erase(unit);
	if (!name.empty() && name[0] >= 'a' && name[0] <= 'z') name[0] = static_cast<char>(name[0] - 'a' + 'A');
	return name;
}
