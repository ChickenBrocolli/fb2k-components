#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "groups/group_preset.h"
#include "groups/cover_lines.h"

// Which tracks share a header and which share a cover: the keys the group model compares (group_model.h).
// Standard library only, so the unit tests build without the foobar2000 SDK.
//
// A header key is the values of the preset's header lines. A cover block key is the value of the cover key pattern and
// of every line that shows beside the cover, so the covers split where something on screen changes and nowhere else:
// a hidden line does not split them, and a preset that shows the picture alone splits on its cover key only.

// Between the values of a key.
constexpr char kKeyPartSeparator = kValueSeparator;

inline std::string JoinKeyParts(const std::vector<std::string>& values) {
	std::string key;
	for (size_t index = 0; index < values.size(); ++index) {
		if (index > 0) key += kKeyPartSeparator;
		key += values[index];
	}
	return key;
}

// The values a key was joined from: for a header key, the text of each header line. An empty value keeps its place.
inline std::vector<std::string> SplitKeyParts(const std::string& key) {
	std::vector<std::string> values(1);
	for (const char c : key) {
		if (c == kKeyPartSeparator) values.emplace_back();
		else values.back() += c;
	}
	return values;
}

// A field that reads as missing in a cover block key: the bitrate, which differs between the tracks of one release and
// would split its cover.
inline bool IsLeftOutOfBlockKeys(std::string_view fieldName) {
	constexpr std::string_view bitrate = "bitrate";
	if (fieldName.size() != bitrate.size()) return false;
	for (size_t index = 0; index < bitrate.size(); ++index) {
		const char c = fieldName[index];
		if ((c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c) != bitrate[index]) return false;
	}
	return true;
}

// What a cover block key is made of. Each pattern is formatted once for a track, with the fields of
// IsLeftOutOfBlockKeys missing. A part is the whole text of a pattern, or one line of it, cut at lineBreak.
struct BlockKeyPlan {
	struct Part {
		size_t pattern;
		std::optional<size_t> line;
	};
	std::vector<std::string> patterns;
	std::vector<Part> parts;
	char lineBreak = '|';
};

// The cover key, then the lines that split covers. While every line of the cover text shows and splits, the whole
// formatted cover text is one part, so older presets split where they always did. Otherwise each line is a part, and
// the lines that are pieces of the cover text share one formatting of it.
inline BlockKeyPlan PlanBlockKey(const GroupPreset& preset, const CoverLines& cover) {
	BlockKeyPlan plan;
	plan.lineBreak = cover.lineBreak;
	plan.patterns.push_back(preset.coverKeyPattern);
	plan.parts.push_back({ 0, std::nullopt });
	bool allSplit = true;
	for (const CoverLine& line : cover.lines) allSplit = allSplit && line.splits;
	if (cover.lines.empty()) return plan;
	if (cover.wholeText && allSplit) {
		plan.patterns.push_back(cover.text);
		plan.parts.push_back({ 1, std::nullopt });
		return plan;
	}
	std::optional<size_t> coverText;
	for (const CoverLine& line : cover.lines) {
		if (!line.splits) continue;
		if (line.piece) {
			if (!coverText) {
				coverText = plan.patterns.size();
				plan.patterns.push_back(cover.text);
			}
			plan.parts.push_back({ *coverText, line.piece });
		} else {
			plan.parts.push_back({ plan.patterns.size(), std::nullopt });
			plan.patterns.push_back(line.pattern);
		}
	}
	return plan;
}

inline BlockKeyPlan PlanBlockKey(const GroupPreset& preset) {
	return PlanBlockKey(preset, ResolveCoverLines(preset));
}

// The cover block key of one track. format(index) gives the text of plan.patterns[index] for that track.
template <typename Format>
std::string BlockKey(const BlockKeyPlan& plan, Format&& format) {
	std::vector<std::optional<std::string>> texts(plan.patterns.size());
	std::vector<std::string> values;
	for (const BlockKeyPlan::Part& part : plan.parts) {
		std::optional<std::string>& text = texts[part.pattern];
		if (!text) text = format(part.pattern);
		if (!part.line) {
			values.push_back(*text);
			continue;
		}
		const std::vector<std::string> lines = PatternLines(*text, plan.lineBreak);
		values.push_back(*part.line < lines.size() ? lines[*part.line] : std::string());
	}
	return JoinKeyParts(values);
}
