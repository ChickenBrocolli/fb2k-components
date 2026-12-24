#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "common/tab_lines.h"
#include "groups/cover_lines.h"
#include "groups/group_preset.h"
#include "groups/info_lines.h"
#include "groups/preset_lists.h"

// Reads the preset lists of 0.12 and before, so a preset saved then draws the same now.
// Standard library only, so the unit tests build without the foobar2000 SDK.
//
// An old preset had one header pattern and one cover pattern, which both chose the tracks of a cover and was the text
// beside it, behind a "show the cover text" flag. An old line: name, sort pattern, header pattern, cover pattern,
// flags (1 cover text, 2 hide uniform labels, 4 ignored), then the labels.
//
// 0.12 split the covers on the whole pattern, whatever lines were picked. With the text shown and no lines picked, the
// cover key stays empty: the text alone splits the covers, as the pattern did. Otherwise the pattern becomes the cover
// key, as picked lines alone split only where they change (group_keys.h). With the text hidden, lines picked in the
// panel were shown even then, so such a preset keeps showing them (pickedInfoLines names the presets with picked lines).
// The right ends show as the old settings say (OldRightEnds).
//
// A preset 0.12 shipped whose cover text wrote the names of its lines in it ("Year    [%date%]"), saved just as 0.12
// shipped it (k012AlbumPresets), takes the cover text of the shipped preset of its name as it is now, with the names in
// its lines' names (DefaultGroupPresets). A preset changed in any way keeps its text as it was.
inline std::vector<GroupPreset> MigrateOldPresets(const std::string& text, const PresetLists& pickedInfoLines, const OldRightEnds& oldRightEnds = {}) {
	constexpr char k012AlbumPresets[] =
		"Album / Disc\t%path_sort%\t[%album%]\t[%artist%]|Year    [%date%]|Codec  [%codec%]|Bitrate  [%bitrate%]kbps|Sample [%samplerate%]Hz|[%comment%]\t3\t[Disc %discnumber%]\n"
		"Album\t%path_sort%\t[%album%]\t[%artist%]|Year    [%date%]|Codec  [%codec%]|Bitrate  [%bitrate%]kbps|Sample [%samplerate%]Hz|[%comment%]\t1\n";
	const std::vector<std::vector<std::string>> shipped = SplitFieldLines(k012AlbumPresets);
	std::vector<GroupPreset> presets;
	for (const std::vector<std::string>& fields : SplitFieldLines(text)) {
		if (fields.size() < 5 || fields[0].empty() || fields[0] == kUngroupedPresetMark) continue;
		const int flags = std::atoi(fields[4].c_str());
		const bool textShown = (flags & kPresetCoverText) != 0;
		const bool picked = ListOfPreset(pickedInfoLines, fields[0]).has_value();
		const bool linesShown = textShown || picked;
		presets.push_back({ fields[0], fields[1], { { fields[2] } }, textShown && !picked ? std::string() : fields[3], fields[3],
			linesShown ? CoverDisplay::ImageAndText : CoverDisplay::Image, {}, (flags & kPresetHideUniformLabels) != 0 });
		for (size_t label = 5; label < fields.size(); ++label) presets.back().labelLines.push_back({ fields[label] });
		GiveHeaderOldRightEnd(presets.back(), { kDefaultRightEndPattern, oldRightEnds.header });
		GiveLabelsOldRightEnd(presets.back(), { kDefaultRightEndPattern, oldRightEnds.labels }, oldRightEnds);
		if (std::find(shipped.begin(), shipped.end(), fields) == shipped.end()) continue;
		const std::vector<GroupPreset> defaults = DefaultGroupPresets();
		if (const std::optional<size_t> now = FindPresetByName(defaults, fields[0])) {
			presets.back().coverPattern = defaults[*now].coverPattern;
			presets.back().coverLines = defaults[*now].coverLines;
		}
	}
	return presets;
}

// The preset with the info popup's choice saved for it (picked, info_lines.h) made part of its cover text, so it shows
// the lines the popup showed, in the popup's order and with the same names:
// - The entries come first, in their order. An item ("@date") becomes a line of the item's pattern, named by the item
//   while it names itself (ItemCoverLineName), in the place of the line of the cover text that stood for it
//   (EntryOfPatternLine), or new. Any other entry is the line written so, or with a piece of it so (0.12 saved pieces);
//   an entry the cover text no longer has shows nothing and is dropped.
// - The other lines of the cover text follow, hidden.
// - A cover text whose lines stand alone keeps how it breaks (CoverBreaks). Any other is written again as its lines on
//   their own (WholePatternOf), with plain breaks, as the popup showed each line, unless one cannot stand alone: such a
//   text keeps its lines in their order, the entries shown and an item the text lacks added last.
// - A line listed by its entry, or by its line as written, stays listed.
// Without a choice, or without a cover text (which showed nothing), the preset is as it was. So is one whose lines are
// marked (GroupPreset::coverLinesMarked): the preset editor wrote it, after the popup was gone.
inline GroupPreset FoldPickedLines(GroupPreset preset, const std::optional<std::vector<std::string>>& picked) {
	if (!picked || preset.coverPattern.empty() || preset.coverLinesMarked) return preset;
	const std::vector<std::string> pieces = PatternLines(preset.coverPattern);
	const CoverText text = SplitCoverText(preset.coverPattern);
	const bool cut = text.lines.size() == pieces.size();
	const std::vector<std::string>& written = cut ? text.lines : pieces;
	std::vector<std::optional<std::string>> alone(written.size());
	bool allAlone = true;
	for (size_t index = 0; index < written.size(); ++index) {
		alone[index] = cut ? std::optional<std::string>(written[index]) : WholePatternOf(pieces[index]);
		allAlone = allAlone && alone[index].has_value();
	}
	// Lines named as written are found first, so an item takes a line no written entry names (as the popup found them).
	std::vector<bool> used(written.size(), false);
	std::vector<std::optional<size_t>> found(picked->size());
	for (const bool items : { false, true }) {
		for (size_t at = 0; at < picked->size(); ++at) {
			const std::string& entry = (*picked)[at];
			if ((InfoItemOfEntry(entry) != nullptr) != items) continue;
			for (size_t index = 0; index < written.size(); ++index) {
				const bool names = items ? EntryOfPatternLine(written[index]) == entry : written[index] == entry || pieces[index] == entry;
				if (used[index] || !names) continue;
				used[index] = true;
				found[at] = index;
				break;
			}
		}
	}
	const auto listed = [&](const std::string& entry) {
		return std::find(preset.listedLines.begin(), preset.listedLines.end(), entry) != preset.listedLines.end();
	};
	struct Line {
		std::string pattern;
		CoverLineInfo info;
		bool lists = false;
	};
	// The line an entry shows, if any.
	const auto entryLine = [&](size_t at) -> std::optional<Line> {
		const std::string& entry = (*picked)[at];
		const std::optional<size_t> source = found[at];
		Line line;
		if (const InfoItem* item = InfoItemOfEntry(entry)) {
			line.pattern = allAlone || !source ? item->pattern : written[*source];
			line.info.name = ItemCoverLineName(*item);
		} else if (source) {
			line.pattern = allAlone ? *alone[*source] : written[*source];
			line.info.name = CoverLineAt(preset, *source).name;
		} else {
			return std::nullopt;
		}
		line.lists = listed(entry) || (source && listed(written[*source]));
		return line;
	};
	const auto hiddenLine = [&](size_t index) {
		return Line{ allAlone ? *alone[index] : written[index], { CoverLineAt(preset, index).name, false },
			listed(written[index]) || listed(EntryOfPatternLine(written[index])) };
	};
	std::vector<Line> lines;
	if (allAlone) {
		for (size_t at = 0; at < picked->size(); ++at) {
			if (std::optional<Line> line = entryLine(at)) lines.push_back(std::move(*line));
		}
		for (size_t index = 0; index < written.size(); ++index) {
			if (!used[index]) lines.push_back(hiddenLine(index));
		}
	} else {
		for (size_t index = 0; index < written.size(); ++index) {
			const auto at = std::find(found.begin(), found.end(), std::optional<size_t>(index));
			lines.push_back(at == found.end() ? hiddenLine(index) : *entryLine(static_cast<size_t>(at - found.begin())));
		}
		for (size_t at = 0; at < picked->size(); ++at) {
			if (!found[at] && InfoItemOfEntry((*picked)[at])) lines.push_back(*entryLine(at));
		}
	}
	std::vector<std::string> patterns;
	preset.coverLines.clear();
	preset.listedLines.clear();
	for (Line& line : lines) {
		if (line.lists && std::find(preset.listedLines.begin(), preset.listedLines.end(), line.pattern) == preset.listedLines.end()) {
			preset.listedLines.push_back(line.pattern);
		}
		patterns.push_back(std::move(line.pattern));
		preset.coverLines.push_back(std::move(line.info));
	}
	preset.coverPattern = JoinCoverText(patterns, allAlone && cut ? text.breaks : CoverBreaks::Plain);
	TrimCoverLines(preset.coverLines);
	return preset;
}

struct ReadPresets {
	std::vector<GroupPreset> presets;
	// Whether old settings went into them (OldRightEnds, or the info popup's choices). Then the caller saves them, so
	// those settings are not read for them again.
	bool changed = false;
};

// The saved presets: the current list, or else the list of 0.12 and before, or else the shipped presets. foldPicked:
// each preset takes the info popup's choice for it from pickedInfoLines (FoldPickedLines), which is done only once for a
// profile.
inline ReadPresets ReadSavedPresets(const std::string& saved, const std::string& oldSaved, const PresetLists& pickedInfoLines,
	const OldRightEnds& oldRightEnds, bool foldPicked) {
	const auto read = [&](const OldRightEnds& old, bool fold) {
		std::vector<GroupPreset> presets = ParsePresets(saved, old);
		if (presets.empty()) presets = MigrateOldPresets(oldSaved, pickedInfoLines, old);
		if (presets.empty()) presets = DefaultGroupPresets(old);
		if (fold) {
			for (GroupPreset& preset : presets) preset = FoldPickedLines(std::move(preset), ListOfPreset(pickedInfoLines, preset.name));
		}
		return presets;
	};
	ReadPresets result{ read(oldRightEnds, foldPicked) };
	result.changed = result.presets != read(OldRightEnds{}, false);
	return result;
}

// The presets a settings file gives: its lines in the current form, or else its lines in the old form. A preset with the
// name of an earlier one is left out. Nothing when the file has neither list. oldRightEnds and pickedInfoLines come from
// the file's own settings.
inline std::optional<std::vector<GroupPreset>> PresetsOfSettingsFile(const std::optional<std::vector<std::string>>& lines,
	const std::optional<std::vector<std::string>>& oldLines, const PresetLists& pickedInfoLines, const OldRightEnds& oldRightEnds) {
	if (!lines && !oldLines) return std::nullopt;
	std::string text;
	for (const std::string& line : lines ? *lines : *oldLines) text += line + '\n';
	std::vector<GroupPreset> presets;
	for (GroupPreset& preset : lines ? ParsePresets(text, oldRightEnds) : MigrateOldPresets(text, pickedInfoLines, oldRightEnds)) {
		if (!FindPresetByName(presets, preset.name)) presets.push_back(FoldPickedLines(std::move(preset), ListOfPreset(pickedInfoLines, preset.name)));
	}
	return presets;
}
