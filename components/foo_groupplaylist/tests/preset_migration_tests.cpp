#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "common/settings_file.h"
#include "groups/preset_migration.h"
#include "preset_editor/preset_lines.h"
#include "shown_cover_lines.h"

namespace {

GroupPreset ShippedPreset(const std::string& name) {
	for (const GroupPreset& preset : DefaultGroupPresets()) {
		if (preset.name == name) return preset;
	}
	return {};
}

std::vector<std::string> ShownLines(const GroupPreset& preset) {
	return ShownCoverLines(ResolveCoverLines(preset));
}

// Lists as 0.12 saved them: name, sort, header, cover, flags, labels.
constexpr char kTextShown[] = "Album\t%path_sort%\t[%album%]\t[%artist%]|Year [%date%]\t1\t[Disc %discnumber%]\n";
constexpr char kTextHidden[] = "Artist\t%path_sort%\t[%album artist%]\t[%album%]\t0\t[%date%]\t[Disc %discnumber%]\n";

void AnOldPresetThatShowedItsTextKeepsItAndGetsNoCoverKey() {
	const std::vector<GroupPreset> presets = MigrateOldPresets(kTextShown, {});
	CHECK(presets.size() == 1);
	if (presets.size() != 1) return;
	const GroupPreset& preset = presets[0];
	CHECK(preset.name == "Album");
	CHECK(preset.sortPattern == "%path_sort%");
	CHECK(HeaderPatterns(preset) == std::vector<std::string>{ "[%album%]" });
	CHECK(preset.coverKeyPattern.empty());
	CHECK(preset.coverPattern == "[%artist%]|Year [%date%]");
	CHECK(preset.coverDisplay == CoverDisplay::ImageAndText);
	CHECK(LabelPatterns(preset) == std::vector<std::string>{ "[Disc %discnumber%]" });
	CHECK(!preset.hideUniformLabels);
}

void AnOldPresetThatHidItsTextKeepsItsPatternAsTheCoverKey() {
	const std::vector<GroupPreset> presets = MigrateOldPresets(kTextHidden, {});
	CHECK(presets.size() == 1);
	if (presets.size() != 1) return;
	const GroupPreset& preset = presets[0];
	CHECK(HeaderPatterns(preset) == std::vector<std::string>{ "[%album artist%]" });
	CHECK(preset.coverKeyPattern == "[%album%]");
	CHECK(preset.coverPattern == "[%album%]");
	CHECK(preset.coverDisplay == CoverDisplay::Image);
	CHECK((LabelPatterns(preset) == std::vector<std::string>{ "[%date%]", "[Disc %discnumber%]" }));
}

// In the 0.12 form, picked lines show beside the cover even with the text switched off.
void AnOldPresetThatHidItsTextButHadPickedLinesStillShowsThem() {
	const PresetLists picked = { { "artist", { "@date", "@genre" } } };
	const std::vector<GroupPreset> presets = MigrateOldPresets(std::string(kTextHidden) + kTextShown, picked);
	CHECK(presets.size() == 2);
	if (presets.size() != 2) return;
	CHECK(presets[0].coverDisplay == CoverDisplay::ImageAndText);
	CHECK(presets[0].coverKeyPattern == "[%album%]");
	CHECK(presets[0].coverPattern == "[%album%]");
	CHECK(presets[1].coverDisplay == CoverDisplay::ImageAndText);
	CHECK(presets[1].coverKeyPattern.empty());
}

void TheOldFlagNumbersKeepTheirMeaning() {
	const auto flagged = [](const char* flags) {
		const std::vector<GroupPreset> presets = MigrateOldPresets(std::string("A\ts\th\tc\t") + flags + "\n", {});
		CHECK(presets.size() == 1);
		return presets.empty() ? GroupPreset{} : presets[0];
	};
	CHECK(flagged("0").coverDisplay == CoverDisplay::Image && !flagged("0").hideUniformLabels);
	CHECK(flagged("1").coverDisplay == CoverDisplay::ImageAndText && !flagged("1").hideUniformLabels);
	CHECK(flagged("2").coverDisplay == CoverDisplay::Image && flagged("2").hideUniformLabels);
	// 4, hidden from the Groups menu, is ignored, as the menu lists every preset. The other flags still count.
	CHECK(flagged("4").coverDisplay == CoverDisplay::Image && !flagged("4").hideUniformLabels);
	CHECK(flagged("7").coverDisplay == CoverDisplay::ImageAndText && flagged("7").hideUniformLabels);
}

void ABrokenOldLineIsSkippedAndTheRestIsKept() {
	const std::string none = std::string(kUngroupedPresetMark) + "\ts\th\tc\t0\n";
	const std::vector<GroupPreset> presets = MigrateOldPresets("too\tfew\tfields\n\tsort\theader\tcover\t1\n" + none + "Good\tsort\theader\tcover\t1\tlabel\n", {});
	CHECK(presets.size() == 1);
	if (presets.size() == 1) CHECK(presets[0].name == "Good");
}

// The presets 0.12 ships. Whether a label that is the same for the whole group hides stays as saved: only a new
// installation hides it in every preset that can.
void TheOldDefaultPresetsMigrateToTheSameHeadersLabelsAndTexts() {
	const std::string oldDefaults =
		"Artist / Cover / Album\t%path_sort%\t[%album artist%]\t[%album%]\t0\t['['%date%']' ][%album%]\t[Disc %discnumber%]\n"
		"Artist / Cover + Album Info\t%path_sort%\t[%album artist%]\t[%album%|][%date%|][%genre%]\t1\t[Disc %discnumber%]\n"
		"Artist - Album / Cover\t%path_sort%\t[%album artist% - ]['['%date%']' ][%album%]\t[%album%]\t2\t[Disc %discnumber%]\n"
		"Artist / Cover\t%path_sort%\t[%album artist%]\t[%album%]\t0\n"
		"Album / Disc\t%path_sort%\t[%album%]\t[%artist%]|Year    [%date%]|Codec  [%codec%]|Bitrate  [%bitrate%]kbps|Sample [%samplerate%]Hz|[%comment%]\t3\t[Disc %discnumber%]\n"
		"Album\t%path_sort%\t[%album%]\t[%artist%]|Year    [%date%]|Codec  [%codec%]|Bitrate  [%bitrate%]kbps|Sample [%samplerate%]Hz|[%comment%]\t1\n";
	const std::vector<GroupPreset> migrated = MigrateOldPresets(oldDefaults, {});
	const std::vector<GroupPreset> defaults = DefaultGroupPresets();
	CHECK(migrated.size() == defaults.size());
	for (size_t index = 0; index < migrated.size() && index < defaults.size(); ++index) {
		CHECK(migrated[index].name == defaults[index].name);
		CHECK(HeaderPatterns(migrated[index]) == HeaderPatterns(defaults[index]));
		CHECK(migrated[index].coverPattern == defaults[index].coverPattern);
		CHECK(migrated[index].coverLines == defaults[index].coverLines);
		CHECK(migrated[index].coverDisplay == defaults[index].coverDisplay);
		CHECK(migrated[index].labelLines == defaults[index].labelLines);
	}
	const std::vector<bool> hidesAsSaved = { false, false, true, false, true, false };
	for (size_t index = 0; index < migrated.size() && index < hidesAsSaved.size(); ++index) CHECK(migrated[index].hideUniformLabels == hidesAsSaved[index]);
}

// Of the album presets 0.12 shipped, those saved just as shipped take the names of their lines out of their text; one
// changed in any way keeps its text. Read again, or saved and read, they stay the same.
void TheShippedAlbumPresetsOf012TakeTheirNamesOutOfTheirTextOnce() {
	const std::string shipped = "Album\t%path_sort%\t[%album%]\t[%artist%]|Year    [%date%]|Codec  [%codec%]|Bitrate  [%bitrate%]kbps|Sample [%samplerate%]Hz|[%comment%]\t1\n";
	const std::string changed = "Album 2\t%path_sort%\t[%album%]\t[%artist%]|Year   [%date%]|Codec  [%codec%]|Bitrate  [%bitrate%]kbps|Sample [%samplerate%]Hz|[%comment%]\t1\n";
	const std::string otherFlags = "Album\t%path_sort%\t[%album%]\t[%artist%]|Year    [%date%]|Codec  [%codec%]|Bitrate  [%bitrate%]kbps|Sample [%samplerate%]Hz|[%comment%]\t3\n";
	const std::vector<GroupPreset> migrated = MigrateOldPresets(shipped + changed, {});
	CHECK(migrated.size() == 2);
	if (migrated.size() != 2) return;
	CHECK((ShownLines(migrated[0]) == std::vector<std::string>{ "[%artist%]", "{Year}: [%date%]", "{Codec}: [%codec%]", "{Bitrate}: [%bitrate%]kbps", "{Sample rate}: [%samplerate%]Hz", "[%comment%]" }));
	CHECK(migrated[0].coverPattern == ShippedPreset("Album").coverPattern && migrated[0].coverLines == ShippedPreset("Album").coverLines);
	CHECK(migrated[1].coverPattern == "[%artist%]|Year   [%date%]|Codec  [%codec%]|Bitrate  [%bitrate%]kbps|Sample [%samplerate%]Hz|[%comment%]");
	CHECK(migrated[1].coverLines.empty());
	const std::vector<GroupPreset> other = MigrateOldPresets(otherFlags, {});
	CHECK(other.size() == 1 && other[0].coverPattern.find("Year    [%date%]") != std::string::npos);
	CHECK(MigrateOldPresets(shipped + changed, {}) == migrated);
	CHECK(ParsePresets(SerializePresets(migrated)) == migrated);
	const ReadPresets read = ReadSavedPresets("", shipped + changed, {}, OldRightEnds{}, true);
	CHECK(read.presets == migrated);
	const ReadPresets again = ReadSavedPresets(SerializePresets(read.presets), shipped + changed, {}, OldRightEnds{}, false);
	CHECK(!again.changed && again.presets == migrated);
}

// A file exported by 0.12: the presets under groupPreset in the old form, the picked lines beside them.
void ASettingsFileOfAnOlderVersionGivesItsPresets() {
	SettingsWriter writer;
	writer.AddList("groupPresets", "groupPreset", { "Artist\t%path_sort%\t[%album artist%]\t[%album%]\t0\t[Disc %discnumber%]",
		"Album\t%path_sort%\t[%album%]\t[%artist%]|[%date%]\t3", "album\t\t\t\t0" });
	writer.AddList("infoLines", "infoLine", { "artist\t@date" });
	const std::optional<SettingsEntries> entries = ParseSettingsText(writer.Text());
	CHECK(entries.has_value());
	if (!entries) return;
	const std::optional<std::vector<std::string>> infoLines = SettingList(*entries, "infoLines", "infoLine");
	CHECK(infoLines && infoLines->size() == 1);
	if (!infoLines || infoLines->size() != 1) return;
	const std::optional<std::vector<GroupPreset>> presets = PresetsOfSettingsFile(SettingList(*entries, "groupPresetLines", "groupPresetLine"),
		SettingList(*entries, "groupPresets", "groupPreset"), ParsePresetLists((*infoLines)[0] + "\n"), OldRightEnds{ false, true });
	CHECK(presets && presets->size() == 2);
	if (!presets || presets->size() != 2) return;
	CHECK((*presets)[0].name == "Artist" && (*presets)[0].coverDisplay == CoverDisplay::ImageAndText && (*presets)[0].coverKeyPattern == "[%album%]");
	// It takes the file's choice: the year it picked, named, then its own line, hidden.
	CHECK((*presets)[0].coverPattern == "[%date%]|[%album%]");
	CHECK(((*presets)[0].coverLines == std::vector<CoverLineInfo>{ { "@date" }, { "", false } }));
	CHECK(LabelPatterns((*presets)[0]) == std::vector<std::string>{ "[Disc %discnumber%]" });
	CHECK((*presets)[1].name == "Album" && (*presets)[1].coverDisplay == CoverDisplay::ImageAndText && (*presets)[1].coverKeyPattern.empty());
	CHECK((*presets)[1].coverPattern == "[%artist%]|[%date%]" && (*presets)[1].hideUniformLabels);
	// The file's track summary setting, labels only, shows the right ends.
	for (const GroupPreset& preset : *presets) {
		CHECK(preset.headerLines[0].end == (RightEnd{ kDefaultRightEndPattern, false }) && preset.listedLines.empty());
		for (const LabelLine& line : preset.labelLines) CHECK(line.end == RightEnd{});
	}
}

void ASettingsFileOfThisVersionGivesItsPresetsAndIgnoresOldLines() {
	const std::vector<GroupPreset> saved = { { "Stacked", "%path_sort%", { { "[%album artist%]" }, { "[%album%]", {}, { "%gp_size%", false } } }, "[%album%]", "[%genre%]", CoverDisplay::Text, { { "[Disc %discnumber%]" } } } };
	std::string line = SerializePresets(saved);
	line.pop_back();
	SettingsWriter writer;
	writer.AddList("groupPresetLines", "groupPresetLine", { line, line });
	writer.AddList("groupPresets", "groupPreset", { "Old\ts\th\tc\t0" });
	const std::optional<SettingsEntries> entries = ParseSettingsText(writer.Text());
	CHECK(entries.has_value());
	if (!entries) return;
	const std::optional<std::vector<GroupPreset>> presets = PresetsOfSettingsFile(SettingList(*entries, "groupPresetLines", "groupPresetLine"),
		SettingList(*entries, "groupPresets", "groupPreset"), {}, OldRightEnds{ false, false });
	CHECK(presets && presets->size() == 1);
	if (!presets || presets->size() != 1) return;
	CHECK((*presets)[0].name == "Stacked" && (*presets)[0].coverDisplay == CoverDisplay::Text);
	CHECK((HeaderPatterns((*presets)[0]) == std::vector<std::string>{ "[%album artist%]", "[%album%]" }));
	// Its lines keep the right ends saved with them, whatever the file's track summary setting.
	CHECK((*presets)[0].headerLines == saved[0].headerLines && (*presets)[0].labelLines == saved[0].labelLines);
}

void ASettingsFileSavedBeforeTheRightEndsFollowsItsSetting() {
	SettingsWriter writer;
	writer.AddList("groupPresetLines", "groupPresetLine", { "Album\t%path_sort%\t3\t[%album%]\t[%date%]\t1\t[%album%]\t[Disc %discnumber%]" });
	const std::optional<SettingsEntries> entries = ParseSettingsText(writer.Text());
	CHECK(entries.has_value());
	if (!entries) return;
	const std::optional<std::vector<GroupPreset>> presets = PresetsOfSettingsFile(SettingList(*entries, "groupPresetLines", "groupPresetLine"),
		SettingList(*entries, "groupPresets", "groupPreset"), {}, OldRightEnds{ true, false });
	CHECK(presets && presets->size() == 1);
	if (!presets || presets->size() != 1) return;
	CHECK((*presets)[0].headerLines[0].end == RightEnd{});
	CHECK(((*presets)[0].labelLines == std::vector<LabelLine>{ { "[Disc %discnumber%]", { kDefaultRightEndPattern, false } } }));
}

void CoverLineNamesGoOutAndComeBackWithTheFile() {
	GroupPreset preset{ "Named", "%path_sort%", { { "[%album%]" } }, "[%album%]", "[%date%]|[%label%]|[%artist%]", CoverDisplay::ImageAndText, {} };
	preset.coverLines = { { "@date" }, { "Record label" }, { "", false } };
	std::string line = SerializePresets({ preset });
	line.pop_back();
	SettingsWriter writer;
	writer.AddList("groupPresetLines", "groupPresetLine", { line });
	const std::optional<SettingsEntries> entries = ParseSettingsText(writer.Text());
	CHECK(entries.has_value());
	if (!entries) return;
	const std::optional<std::vector<GroupPreset>> presets = PresetsOfSettingsFile(SettingList(*entries, "groupPresetLines", "groupPresetLine"),
		SettingList(*entries, "groupPresets", "groupPreset"), {}, OldRightEnds{});
	CHECK(presets && presets->size() == 1);
	if (!presets || presets->size() != 1) return;
	CHECK((*presets)[0].coverPattern == preset.coverPattern);
	CHECK((*presets)[0].coverLines == preset.coverLines);
}

void ASettingsFileWithoutPresetsGivesNone() {
	CHECK(!PresetsOfSettingsFile(std::nullopt, std::nullopt, {}, {}).has_value());
}

// A list of 0.12 read with the track summary off: the presets hide the right ends and are saved so. Read again, with the
// setting either way, they stay as saved and need no saving.
void TheOldTrackSummarySettingMovesIntoThePresetsOnce() {
	const OldRightEnds off{ false, false };
	const ReadPresets first = ReadSavedPresets("", kTextShown, {}, off, true);
	CHECK(first.changed);
	CHECK(first.presets.size() == 1 && !first.presets[0].headerLines[0].end.shown && !first.presets[0].labelLines[0].end.shown);
	const std::string saved = SerializePresets(first.presets);
	for (const OldRightEnds old : { off, OldRightEnds{} }) {
		const ReadPresets again = ReadSavedPresets(saved, kTextShown, {}, old, false);
		CHECK(!again.changed);
		CHECK(again.presets == first.presets);
	}
}

// The shipped presets of a list never saved, the same way.
void ANeverSavedListTakesTheOldTrackSummarySettingOnce() {
	const OldRightEnds labelsOff{ true, false };
	const ReadPresets first = ReadSavedPresets("", "", {}, labelsOff, true);
	CHECK(first.changed);
	CHECK(first.presets == DefaultGroupPresets(labelsOff));
	const ReadPresets again = ReadSavedPresets(SerializePresets(first.presets), "", {}, OldRightEnds{}, false);
	CHECK(!again.changed && again.presets == first.presets);
}

// The label levels hidden from the label rows' menu of 0.12 turn off the right end of those lines only, in a list of
// 0.12, in a list saved before each line had its right end, and in the shipped presets of a list never saved. They are
// saved so once; read again, with the hidden levels still there (as 0.12 keeps them) or gone, nothing changes.
void TheHiddenLabelLevelsMoveIntoTheirLinesOnce() {
	OldRightEnds hidden;
	hidden.hiddenLabels = { { "artist", { "[Disc %discnumber%]" } }, { "Artist / Cover / Album", { "['['%date%']' ][%album%]" } } };
	const std::string sharedLine = "Artist\t%path_sort%\t32\t[%album%]\t[%album%]\t1\t[%album artist%]\te\t1\tf\t1\t0\t[%date%]\t[Disc %discnumber%]\n";
	const std::vector<std::pair<std::string, std::string>> lists = { { "", kTextHidden }, { sharedLine, "" }, { "", "" } };
	for (const auto& [saved, oldSaved] : lists) {
		const ReadPresets first = ReadSavedPresets(saved, oldSaved, {}, hidden, false);
		CHECK(first.changed);
		const std::optional<size_t> artist = FindPresetByName(first.presets, saved.empty() && oldSaved.empty() ? "Artist / Cover / Album" : "Artist");
		CHECK(artist.has_value());
		if (!artist) continue;
		const std::vector<LabelLine>& labels = first.presets[*artist].labelLines;
		CHECK(labels.size() == 2 && labels[0].end.shown != labels[1].end.shown);
		CHECK(labels.size() == 2 && labels[0].end.pattern == labels[1].end.pattern);
		if (!saved.empty()) CHECK((labels == std::vector<LabelLine>{ { "[%date%]", { "f", true } }, { "[Disc %discnumber%]", { "f", false } } }));
		for (const GroupPreset& preset : first.presets) {
			if (&preset == &first.presets[*artist]) continue;
			for (const LabelLine& line : preset.labelLines) CHECK(line.end.shown);
		}
		const std::string written = SerializePresets(first.presets);
		for (const OldRightEnds& old : { hidden, OldRightEnds{} }) {
			const ReadPresets again = ReadSavedPresets(written, oldSaved, {}, old, false);
			CHECK(!again.changed && again.presets == first.presets);
		}
	}
	// A preset no hidden level names, and a level the preset does not have, change nothing.
	OldRightEnds other;
	other.hiddenLabels = { { "Album", { "[Disc %discnumber%]" } }, { "Artist", { "[%genre%]" } } };
	CHECK(!ReadSavedPresets("", kTextHidden, {}, other, false).changed);
}

// Older lists hold one right end for the whole header, with the labels sharing one or each with its own. The first header
// line takes it as saved, whatever the old settings say, and the lines under it get none.
void TheHeadersOneRightEndGoesToItsFirstLine() {
	const std::string shared = "A\ts\t32\tk\tc\t2\th\ti\te\t0\tf\t1\t0\tlabel\n";
	const std::string labelEnds = "A\ts\t320\tk\tc\t2\th\ti\te\t1\t1\tx\tbold\tsmall\tlabel\tf\t1\n";
	const HeaderLineStyle bold{ kNormalHeaderLinePercent, true };
	const HeaderLineStyle small{ kSmallHeaderLinePercent, false };
	const std::vector<std::pair<std::string, std::vector<HeaderLine>>> lists = {
		{ shared, { { "h", {}, { "e", false } }, { "i", {}, { "", false } } } },
		{ labelEnds, { { "h", bold, { "e", true } }, { "i", small, { "", false } } } },
	};
	for (const auto& [saved, headerLines] : lists) {
		const ReadPresets first = ReadSavedPresets(saved, "", {}, OldRightEnds{ true, true }, false);
		CHECK(first.presets.size() == 1);
		if (first.presets.size() != 1) continue;
		CHECK(first.presets[0].headerLines == headerLines);
		CHECK((first.presets[0].labelLines == std::vector<LabelLine>{ { "label", { "f", true } } }));
		CHECK(ReadSavedPresets(saved, "", {}, OldRightEnds{ false, true }, false).presets == first.presets);
		const ReadPresets again = ReadSavedPresets(SerializePresets(first.presets), "", {}, OldRightEnds{ false, false }, false);
		CHECK(!again.changed && again.presets == first.presets);
	}
}

// With the setting as it ships, nothing differs, so nothing is saved: a list never saved goes on following the shipped
// presets, and a list of 0.12 is read as before.
void TheShippedTrackSummarySettingSavesNothing() {
	const ReadPresets never = ReadSavedPresets("", "", {}, OldRightEnds{}, true);
	CHECK(!never.changed && never.presets == DefaultGroupPresets());
	const ReadPresets old = ReadSavedPresets("", kTextHidden, {}, OldRightEnds{}, true);
	CHECK(!old.changed && old.presets == MigrateOldPresets(kTextHidden, {}));
}

// The year and the record label picked for the shipped Album / Disc come first, named by their items, the year in the
// place of the shipped year line; the preset's other lines follow, hidden.
void APickedChoiceBecomesNamedAndHiddenLines() {
	const GroupPreset folded = FoldPickedLines(ShippedPreset("Album / Disc"), std::vector<std::string>{ "@date", "@label" });
	CHECK(folded.coverPattern == "[%date%]|[%label%]|[%artist%]|[%codec%]|[%bitrate%]kbps|[%samplerate%]Hz|[%comment%]");
	CHECK((folded.coverLines == std::vector<CoverLineInfo>{ { "@date" }, { "@label" }, { "", false }, { "@codec", false }, { "@bitrate", false }, { "@samplerate", false }, { "", false } }));
	CHECK((ShownLines(folded) == std::vector<std::string>{ "{Year}: [%date%]", "{Label}: [%label%]" }));
	// The editor opens it with the names in the name boxes and the other lines unticked.
	const std::vector<PresetLine> lines = LinesOfPreset(folded);
	CHECK(lines[3].pattern == "[%date%]" && lines[3].name == "@date" && lines[3].shown);
	CHECK(lines[5].pattern == "[%artist%]" && lines[5].name.empty() && !lines[5].shown);
	CHECK(PresetWithLines(folded, lines) == folded);
	// An item that names itself, such as the artist, has no name; an entry the cover text lacks is dropped.
	CHECK((ShownLines(FoldPickedLines(ShippedPreset("Album / Disc"), std::vector<std::string>{ "@artist", "Mood [%mood%]" })) == std::vector<std::string>{ "[%artist%]" }));
	// Without a choice, or without cover text, nothing changes.
	CHECK(FoldPickedLines(ShippedPreset("Album / Disc"), std::nullopt) == ShippedPreset("Album / Disc"));
	GroupPreset empty = ShippedPreset("Album / Disc");
	empty.coverPattern.clear();
	CHECK(FoldPickedLines(empty, std::vector<std::string>{ "@date" }) == empty);
}

// The choices move into the presets once: they are saved as folded, and read again, with the choices still there (as
// 0.12 keeps them) and with others, the presets stay as saved. Folding a folded preset again changes nothing.
void ThePickedChoicesMoveIntoThePresetsOnce() {
	const PresetLists picked = { { "album / disc", { "@date", "@label" } } };
	const ReadPresets first = ReadSavedPresets("", "", picked, OldRightEnds{}, true);
	CHECK(first.changed);
	const std::optional<size_t> album = FindPresetByName(first.presets, "Album / Disc");
	CHECK(album.has_value());
	if (!album) return;
	CHECK((ShownLines(first.presets[*album]) == std::vector<std::string>{ "{Year}: [%date%]", "{Label}: [%label%]" }));
	CHECK(FoldPickedLines(first.presets[*album], ListOfPreset(picked, "Album / Disc")) == first.presets[*album]);
	const std::string saved = SerializePresets(first.presets);
	CHECK(ParsePresets(saved) == first.presets);
	for (const PresetLists& later : { picked, PresetLists{ { "Album / Disc", { "@codec" } } } }) {
		const ReadPresets again = ReadSavedPresets(saved, "", later, OldRightEnds{}, false);
		CHECK(!again.changed && again.presets == first.presets);
	}
}

// A cover text that cannot be cut into lines that stand alone, but whose pieces each can, is written again as those
// lines, as the popup showed them. One with a piece that cannot stand alone keeps its text and order.
void ACoverTextThatIsNotCutFoldsAsThePopupShowedIt() {
	GroupPreset preset = PlainGroupPreset();
	preset.name = "P";
	preset.coverDisplay = CoverDisplay::ImageAndText;
	preset.coverPattern = "[%a% - |%b%]";
	const GroupPreset folded = FoldPickedLines(preset, std::vector<std::string>{ "%b%]" });
	CHECK(folded.coverPattern == "%b%|[%a% - ]");
	CHECK((ShownLines(folded) == std::vector<std::string>{ "%b%" }));

	preset.coverPattern = "[%artist%]|'by|on' [%date%]";
	const GroupPreset quoted = FoldPickedLines(preset, std::vector<std::string>{ "on' [%date%]", "@genre" });
	CHECK(quoted.coverPattern == "[%artist%]|'by|on' [%date%]|[%genre%]");
	CHECK((quoted.coverLines == std::vector<CoverLineInfo>{ { "", false }, { "", false }, {}, { "@genre" } }));
}

// A line listed by its entry, an item or a line as written, stays listed as the line it became.
void AListedChoiceStaysListed() {
	GroupPreset preset = ShippedPreset("Album / Disc");
	preset.coverPattern = "[%artist%]|[%date%]|Codec  [%codec%]|[%comment%]";
	preset.coverLines.clear();
	preset.listedLines = { "@genre", "Codec  [%codec%]" };
	const GroupPreset folded = FoldPickedLines(preset, std::vector<std::string>{ "@date", "@genre", "Codec  [%codec%]" });
	CHECK((folded.listedLines == std::vector<std::string>{ "[%genre%]", "Codec  [%codec%]" }));
	const CoverLines cover = ResolveCoverLines(folded);
	CHECK(cover.lines.size() == 3);
	if (cover.lines.size() == 3) CHECK(cover.lines[0].splits && !cover.lines[1].splits && !cover.lines[2].splits);
}

} // namespace

void RunPresetMigrationTests() {
	AnOldPresetThatShowedItsTextKeepsItAndGetsNoCoverKey();
	AnOldPresetThatHidItsTextKeepsItsPatternAsTheCoverKey();
	AnOldPresetThatHidItsTextButHadPickedLinesStillShowsThem();
	TheOldFlagNumbersKeepTheirMeaning();
	ABrokenOldLineIsSkippedAndTheRestIsKept();
	TheOldDefaultPresetsMigrateToTheSameHeadersLabelsAndTexts();
	TheShippedAlbumPresetsOf012TakeTheirNamesOutOfTheirTextOnce();
	ASettingsFileOfAnOlderVersionGivesItsPresets();
	ASettingsFileOfThisVersionGivesItsPresetsAndIgnoresOldLines();
	ASettingsFileSavedBeforeTheRightEndsFollowsItsSetting();
	CoverLineNamesGoOutAndComeBackWithTheFile();
	ASettingsFileWithoutPresetsGivesNone();
	TheOldTrackSummarySettingMovesIntoThePresetsOnce();
	ANeverSavedListTakesTheOldTrackSummarySettingOnce();
	TheHeadersOneRightEndGoesToItsFirstLine();
	TheShippedTrackSummarySettingSavesNothing();
	TheHiddenLabelLevelsMoveIntoTheirLinesOnce();
	APickedChoiceBecomesNamedAndHiddenLines();
	ThePickedChoicesMoveIntoThePresetsOnce();
	ACoverTextThatIsNotCutFoldsAsThePopupShowedIt();
	AListedChoiceStaysListed();
}
