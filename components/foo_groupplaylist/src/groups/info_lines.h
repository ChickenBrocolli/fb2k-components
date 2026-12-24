#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "groups/group_preset.h"
#include "groups/preset_lists.h"
#include "common/tab_lines.h"

// The items of album information a cover text line can name, and the reading of a cover pattern's lines.
// Standard library only, so the unit tests build without the foobar2000 SDK.
//
// An entry stands for a line: "@" and the key of an item of the list below, or a line of the cover pattern as written.
// An item's entry is kept as the name of its line (ReadCoverLineName in cover_lines.h). The info popup of 0.12 and
// before saved the lines picked in it as entries (FoldPickedLines in preset_migration.h).

struct InfoItem {
	const char* key;
	// The English name, translated where it is shown.
	const char* name;
	// The value, a title formatting pattern for the first track of the cover's tracks.
	const char* pattern;
	// Whether the name is shown before the value. Names, such as the artist, are their own label.
	bool labelled;
};

inline const std::vector<InfoItem>& InfoItems() {
	static const std::vector<InfoItem> items = {
		{ "artist", "Artist", "[%artist%]", false },
		{ "album artist", "Album artist", "[%album artist%]", false },
		{ "album", "Album", "[%album%]", false },
		{ "date", "Year", "[%date%]", true },
		{ "genre", "Genre", "[%genre%]", true },
		{ "label", "Label", "[%label%]", true },
		{ "codec", "Codec", "[%codec%]", true },
		{ "bitrate", "Bitrate", "[%bitrate% kbps]", true },
		{ "samplerate", "Sample rate", "[%samplerate% Hz]", true },
		{ "bitspersample", "Bit depth", "[%bitspersample% bit]", true },
		{ "channels", "Channels", "[%channels%]", true },
		{ "comment", "Comment", "[%comment%]", false },
	};
	return items;
}

inline std::string InfoItemEntry(const InfoItem& item) {
	return std::string("@") + item.key;
}

inline const InfoItem* InfoItemOfEntry(const std::string& entry) {
	if (entry.empty() || entry[0] != '@') return nullptr;
	for (const InfoItem& item : InfoItems()) {
		if (entry.compare(1, std::string::npos, item.key) == 0) return &item;
	}
	return nullptr;
}

// The cover pattern cut at every '|', as the panel cuts the text it gives. A '|' inside brackets cuts there too,
// so a part can be a piece of a pattern, such as "][%date%". lineBreak: what stands between the lines (CoverLines).
inline std::vector<std::string> PatternLines(const std::string& pattern, char lineBreak = '|') {
	std::vector<std::string> lines(1);
	for (const char c : pattern) {
		if (c == lineBreak) lines.emplace_back();
		else lines.back() += c;
	}
	return lines;
}

// The field names in a line, such as "date" in "Year    [%date%]". %% is a literal percent sign.
inline std::vector<std::string> FieldNames(const std::string& line) {
	std::vector<std::string> names;
	size_t at = 0;
	while ((at = line.find('%', at)) != std::string::npos) {
		const size_t end = line.find('%', at + 1);
		if (end == std::string::npos) break;
		if (end > at + 1) names.push_back(line.substr(at + 1, end - at - 1));
		at = end + 1;
	}
	return names;
}

// A line of a cover pattern as a pattern of its own, so it gives its value whatever the other lines give. A '|' inside
// brackets cuts a bracket in two ("[%album%|][%date%]" gives "[%album%" and "][%date%]"): a closing bracket with no
// opening one is left out and an opening one with no closing one is closed, which keeps what the line shows. Quoted
// text ('...') counts as text. Nothing when the line cannot stand alone (a function cut in two, or an open quote).
inline std::optional<std::string> WholePatternOf(const std::string& line) {
	std::string pattern;
	int brackets = 0;
	int parentheses = 0;
	bool quoted = false;
	for (const char c : line) {
		if (c == '\'') {
			quoted = !quoted;
		} else if (!quoted) {
			if (c == '[') {
				++brackets;
			} else if (c == ']') {
				if (brackets == 0) continue;
				--brackets;
			} else if (c == '(') {
				++parentheses;
			} else if (c == ')') {
				if (--parentheses < 0) return std::nullopt;
			}
		}
		pattern += c;
	}
	if (quoted || parentheses != 0) return std::nullopt;
	pattern.append(static_cast<size_t>(brackets), ']');
	return pattern;
}

// The entry of a cover pattern's line: the item's for a line whose only field is that of an item, else the line itself.
inline std::string EntryOfPatternLine(const std::string& line) {
	const std::vector<std::string> names = FieldNames(line);
	if (names.size() == 1) {
		for (const InfoItem& item : InfoItems()) {
			if (FieldNames(item.pattern) == names) return InfoItemEntry(item);
		}
	}
	return line;
}
