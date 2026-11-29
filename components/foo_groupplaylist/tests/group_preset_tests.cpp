#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "groups/group_preset.h"

namespace {

void CheckSamePreset(const GroupPreset& actual, const GroupPreset& expected) {
	CHECK(actual.name == expected.name);
	CHECK(actual.sortPattern == expected.sortPattern);
	CHECK(actual.headerPattern == expected.headerPattern);
	CHECK(actual.coverPattern == expected.coverPattern);
	CHECK(actual.showCoverText == expected.showCoverText);
	CHECK(actual.subgroupPatterns == expected.subgroupPatterns);
	CHECK(actual.hideUniformLabels == expected.hideUniformLabels);
	CHECK(actual.showInMenu == expected.showInMenu);
}

void APresetListSurvivesSerializeAndParse() {
	const std::vector<GroupPreset> presets = {
		{ "Plain", "", "[%album%]", "", false, {} },
		{ "With text", "%path_sort%", "[%album artist%]", "[%album%|][%date%]", true, { "[Disc %discnumber%]" } },
		{ "Two levels", "%path_sort%", "", "[%album%]", false, { "[%date%]", "[Disc %discnumber%]" } },
	};
	const std::vector<GroupPreset> parsed = ParsePresets(SerializePresets(presets));
	CHECK(parsed.size() == presets.size());
	for (size_t index = 0; index < parsed.size() && index < presets.size(); ++index) {
		CheckSamePreset(parsed[index], presets[index]);
	}
}

void TheDefaultPresetsSurviveARoundTrip() {
	const std::vector<GroupPreset> defaults = DefaultGroupPresets();
	const std::vector<GroupPreset> parsed = ParsePresets(SerializePresets(defaults));
	CHECK(parsed.size() == defaults.size());
	for (size_t index = 0; index < parsed.size() && index < defaults.size(); ++index) {
		CheckSamePreset(parsed[index], defaults[index]);
	}
}

void AMalformedPresetLineIsSkippedAndTheRestIsKept() {
	const std::vector<GroupPreset> parsed = ParsePresets("too\tfew\tfields\n\tsort\theader\tcover\t1\nGood\tsort\theader\tcover\t1\tlabel\n");
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK(parsed[0].name == "Good");
	CHECK(parsed[0].showCoverText);
	CHECK(parsed[0].subgroupPatterns == std::vector<std::string>{ "label" });
}

void APresetIsFoundByNameWhateverTheLetterCase() {
	const std::vector<GroupPreset> presets = DefaultGroupPresets();
	const std::optional<size_t> found = FindPresetByName(presets, "album / disc");
	CHECK(found.has_value());
	if (found) CHECK(presets[*found].name == "Album / Disc");
	CHECK(!FindPresetByName(presets, "Album / Dis").has_value());
	CHECK(!FindPresetByName(presets, "No such preset").has_value());
}

// Panels saved before the names were capitalized, or before "Album + Disc" became "Album / Disc", hold these.
void EveryOldPresetNameStillFindsItsPreset() {
	const std::vector<GroupPreset> presets = DefaultGroupPresets();
	const std::pair<const char*, const char*> oldNames[] = {
		{ "Artist - album / cover", "Artist - Album / Cover" }, { "Artist / cover + album info", "Artist / Cover + Album Info" },
		{ "Artist / cover / album", "Artist / Cover / Album" }, { "album", "Album" }, { "album + disc", "Album / Disc" },
	};
	for (const auto& [oldName, name] : oldNames) {
		const std::optional<size_t> found = FindPresetByName(presets, oldName);
		CHECK(found.has_value());
		if (found) CHECK(presets[*found].name == name);
	}
}

// Artist first, then album; each from the most detailed to the plainest.
void TheDefaultPresetsRunFromArtistToAlbum() {
	std::vector<std::string> names;
	for (const GroupPreset& preset : DefaultGroupPresets()) names.push_back(preset.name);
	CHECK((names == std::vector<std::string>{ "Artist / Cover / Album", "Artist / Cover + Album Info", "Artist - Album / Cover",
		"Artist / Cover", "Album / Disc", "Album" }));
	CHECK(FindPresetByName(DefaultGroupPresets(), kArtistCoverPresetName).has_value());
}

std::vector<GroupPreset> Named(const std::vector<std::string>& names) {
	std::vector<GroupPreset> presets;
	for (const std::string& name : names) presets.push_back({ name, "", "", "", false, {} });
	return presets;
}

void DistinctPresetNamesPassTheNameCheck() {
	CHECK(CheckPresetNames(Named({ "Album", "Album + Disc" })).problem == PresetNameProblem::None);
	CHECK(CheckPresetNames(DefaultGroupPresets()).problem == PresetNameProblem::None);
}

void AnEmptyOrBlankPresetNameIsReported() {
	const PresetNameCheck check = CheckPresetNames(Named({ "Album", "  " }));
	CHECK(check.problem == PresetNameProblem::Empty);
	CHECK(check.index == 1);
}

void PresetNamesThatDifferOnlyInLetterCaseAreDuplicates() {
	const PresetNameCheck check = CheckPresetNames(Named({ "Album", "Other", "album" }));
	CHECK(check.problem == PresetNameProblem::Duplicate);
	CHECK(check.index == 2);
}

void TheHideUniformLabelsFlagSurvivesARoundTrip() {
	const std::vector<GroupPreset> presets = {
		{ "Both", "", "[%album%]", "", true, { "[Disc %discnumber%]" }, true },
		{ "Neither", "", "[%album%]", "", false, {}, false },
		{ "Hide only", "", "[%album%]", "", false, { "x" }, true },
	};
	const std::vector<GroupPreset> parsed = ParsePresets(SerializePresets(presets));
	CHECK(parsed.size() == 3);
	if (parsed.size() != 3) return;
	CHECK(parsed[0].showCoverText && parsed[0].hideUniformLabels);
	CHECK(!parsed[1].showCoverText && !parsed[1].hideUniformLabels);
	CHECK(!parsed[2].showCoverText && parsed[2].hideUniformLabels);
}

// Lists saved before the flag existed hold "1" or "0" in that field.
void AnOldPresetLineReadsWithTheFlagOff() {
	const std::vector<GroupPreset> parsed = ParsePresets("Old\t\t[%album%]\tcover\t1\t[Disc %discnumber%]\n");
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK(parsed[0].showCoverText);
	CHECK(!parsed[0].hideUniformLabels);
	CHECK(parsed[0].showInMenu);
}

void TheShowInMenuFlagOfAPresetSurvivesARoundTrip() {
	std::vector<GroupPreset> presets = { { "Shown", "", "[%album%]", "", true, {}, true }, { "Hidden", "", "[%album%]", "", false, {}, false } };
	presets[1].showInMenu = false;
	const std::vector<GroupPreset> parsed = ParsePresets(SerializePresets(presets));
	CHECK(parsed.size() == 2);
	if (parsed.size() != 2) return;
	CHECK(parsed[0].showInMenu && parsed[0].showCoverText && parsed[0].hideUniformLabels);
	CHECK(!parsed[1].showInMenu && !parsed[1].showCoverText && !parsed[1].hideUniformLabels);
}

void TheDefaultPresetNameNamesADefaultPreset() {
	CHECK(FindPresetByName(DefaultGroupPresets(), kDefaultGroupPresetName).has_value());
}

// The flag numbers are saved, so a change of their values must fail here.
void TheSavedFlagNumbersNeverChange() {
	GroupPreset preset = { "A", "s", "h", "c", true, {}, true };
	preset.showInMenu = false;
	CHECK(SerializePresets({ preset }) == "A\ts\th\tc\t7\n");
	preset.showCoverText = false;
	preset.showInMenu = true;
	CHECK(SerializePresets({ preset }) == "A\ts\th\tc\t2\n");
}

// The "None" mark stands in for a preset name in a playlist property, so no preset may take it.
void NoPresetCanTakeTheNoneMark() {
	const PresetNameCheck check = CheckPresetNames(Named({ "Album", kUngroupedPresetMark }));
	CHECK(check.problem == PresetNameProblem::Empty);
	CHECK(check.index == 1);
	const std::string text = std::string(kUngroupedPresetMark) + "\ts\th\tc\t0\nGood\ts\th\tc\t0\n";
	const std::vector<GroupPreset> parsed = ParsePresets(text);
	CHECK(parsed.size() == 1);
	if (parsed.size() == 1) CHECK(parsed[0].name == "Good");
}

} // namespace

void RunGroupPresetTests() {
	APresetListSurvivesSerializeAndParse();
	TheDefaultPresetsSurviveARoundTrip();
	AMalformedPresetLineIsSkippedAndTheRestIsKept();
	APresetIsFoundByNameWhateverTheLetterCase();
	EveryOldPresetNameStillFindsItsPreset();
	TheDefaultPresetsRunFromArtistToAlbum();
	DistinctPresetNamesPassTheNameCheck();
	AnEmptyOrBlankPresetNameIsReported();
	PresetNamesThatDifferOnlyInLetterCaseAreDuplicates();
	TheDefaultPresetNameNamesADefaultPreset();
	TheHideUniformLabelsFlagSurvivesARoundTrip();
	AnOldPresetLineReadsWithTheFlagOff();
	TheShowInMenuFlagOfAPresetSurvivesARoundTrip();
	TheSavedFlagNumbersNeverChange();
	NoPresetCanTakeTheNoneMark();
}
