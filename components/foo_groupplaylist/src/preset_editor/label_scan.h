#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "groups/group_model.h"
#include "preset_editor/preset_lines.h"

// The keys and kept answers of LabelRowScan (preset_preview.h), which looks through the whole playlist for a label row
// with the preset being edited, for "No label rows in this playlist".
// Standard library only, so the unit tests build without the foobar2000 SDK.

// Everything the answer depends on in the preset: the headers, what splits the covers (the cover key and, when the text
// shows, the shown text lines and which of them list) and the labels with their setting. The scanned tracks are not in it:
// they stay the same while the editor is open, and a change to their tags drops every answer (LabelScanAnswers::Clear).
inline std::string LabelScanKey(const GroupPreset& preset, const std::vector<PresetLine>& lines) {
	std::string key = std::to_string(preset.hideUniformLabels) + std::to_string(ShowsCoverText(preset.coverDisplay)) + '\n' + preset.coverKeyPattern + '\n';
	for (const HeaderLine& header : preset.headerLines) key += "h" + header.pattern + '\n';
	for (const std::string& listed : preset.listedLines) key += "s" + listed + '\n';
	for (const PresetLine& line : lines) {
		if (line.kind == PresetLineKind::Label) key += "l" + line.pattern + '\n';
		else if (line.kind == PresetLineKind::CoverText && line.shown) key += "c" + line.pattern + '\n';
	}
	return key;
}

// Whether two sorted lists have a value in common, such as the scanned tracks and the tracks whose tags changed.
template <typename T> bool SortedListsShare(const std::vector<T>& a, const std::vector<T>& b) {
	auto inA = a.begin();
	auto inB = b.begin();
	while (inA != a.end() && inB != b.end()) {
		if (*inA < *inB) ++inA;
		else if (*inB < *inA) ++inB;
		else return true;
	}
	return false;
}

// The answers found while the editor is open, by LabelScanKey.
class LabelScanAnswers {
public:
	std::optional<bool> Find(const std::string& key) const {
		const auto found = m_answers.find(key);
		if (found == m_answers.end()) return std::nullopt;
		return found->second;
	}
	void Keep(const std::string& key, bool answer) {
		if (m_answers.size() >= kMost) m_answers.clear();
		m_answers[key] = answer;
	}
	void Clear() { m_answers.clear(); }

private:
	static constexpr size_t kMost = 64;
	std::map<std::string, bool> m_answers;
};
