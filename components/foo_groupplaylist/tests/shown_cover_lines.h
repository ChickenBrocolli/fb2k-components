#pragma once

#include <string>
#include <vector>

#include "groups/cover_lines.h"

// The lines a cover shows, "name: pattern" where there is a name: a written name as written, an item's name in braces,
// such as "{Year}", and a line named after its first field by that field in braces, such as "{%date%}" ("{}" without one).
inline std::vector<std::string> ShownCoverLines(const CoverLines& cover) {
	std::vector<std::string> shown;
	for (const CoverLine& line : cover.lines) {
		std::string name;
		switch (line.name.kind) {
		case CoverLineName::Kind::Written: name = line.name.text; break;
		case CoverLineName::Kind::Item: name = "{" + line.name.text + "}"; break;
		case CoverLineName::Kind::Field: name = line.name.text.empty() ? "{}" : "{%" + line.name.text + "%}"; break;
		}
		shown.push_back(name.empty() ? line.pattern : name + ": " + line.pattern);
	}
	return shown;
}
