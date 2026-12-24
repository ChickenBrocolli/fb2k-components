#pragma once

#include <string>

#include "groups/cover_lines.h"
#include "language/field_names.h"
#include "language/ui_language.h"

// The name a cover text line shows before its value (ReadCoverLineName): an item's name in the UI language, a field's
// as the preset editor's chip names it, any other name as written.
inline std::string CoverLineNameText(const CoverLineName& name) {
	switch (name.kind) {
	case CoverLineName::Kind::Item: return Tr(name.text.c_str());
	case CoverLineName::Kind::Field: return name.text.empty() ? std::string() : ShortFieldName(name.text);
	case CoverLineName::Kind::Written: break;
	}
	return name.text;
}
