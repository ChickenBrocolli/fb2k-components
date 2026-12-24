#pragma once

#include <map>
#include <string>
#include <utility>

#include "groups/group_keys.h"

// Enough of title formatting for the tests' patterns: %field%, [brackets that drop out when no field in them has a
// value] and 'quoted text'. forBlockKey leaves out the fields a block key leaves out, as the panel's hook does.
namespace test_format {

typedef std::map<std::string, std::string> Track;

inline std::pair<std::string, bool> FormatPart(const std::string& pattern, size_t& at, const Track& track, bool forBlockKey) {
	std::string text;
	bool found = false;
	while (at < pattern.size() && pattern[at] != ']') {
		const char c = pattern[at++];
		if (c == '\'') {
			const size_t end = pattern.find('\'', at);
			text += pattern.substr(at, end == std::string::npos ? std::string::npos : end - at);
			at = end == std::string::npos ? pattern.size() : end + 1;
		} else if (c == '[') {
			const std::pair<std::string, bool> inner = FormatPart(pattern, at, track, forBlockKey);
			if (at < pattern.size()) ++at;
			if (inner.second) text += inner.first;
			found = found || inner.second;
		} else if (c == '%') {
			const size_t end = pattern.find('%', at);
			const std::string name = pattern.substr(at, end == std::string::npos ? std::string::npos : end - at);
			at = end == std::string::npos ? pattern.size() : end + 1;
			const auto value = track.find(name);
			if (value == track.end() || (forBlockKey && IsLeftOutOfBlockKeys(name))) {
				text += '?';
			} else {
				text += value->second;
				found = true;
			}
		} else {
			text += c;
		}
	}
	return { text, found };
}

inline std::string Format(const std::string& pattern, const Track& track, bool forBlockKey = true) {
	size_t at = 0;
	return FormatPart(pattern, at, track, forBlockKey).first;
}

} // namespace test_format
