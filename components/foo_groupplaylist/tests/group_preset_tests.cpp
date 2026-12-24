#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "groups/group_preset.h"

namespace {

void CheckSamePreset(const GroupPreset& actual, const GroupPreset& expected) {
	CHECK(actual.name == expected.name);
	CHECK(actual.sortPattern == expected.sortPattern);
	CHECK(HeaderPatterns(actual) == HeaderPatterns(expected));
	CHECK(actual.coverKeyPattern == expected.coverKeyPattern);
	CHECK(actual.coverPattern == expected.coverPattern);
	CHECK(actual.coverDisplay == expected.coverDisplay);
	CHECK(actual.labelLines == expected.labelLines);
	CHECK(actual.hideUniformLabels == expected.hideUniformLabels);
	CHECK(actual.listedLines == expected.listedLines);
	CHECK(actual.coverLines == expected.coverLines);
	CHECK(actual.headerLines == expected.headerLines);
}

void APresetListSurvivesSerializeAndParse() {
	const std::vector<GroupPreset> presets = {
		{ "Plain", "", { { "[%album%]" } }, "", "", CoverDisplay::Image, {} },
		{ "With text", "%path_sort%", { { "[%album artist%]" } }, "[%album%]", "[%album%|][%date%]", CoverDisplay::ImageAndText, { { "[Disc %discnumber%]" } } },
		{ "Two levels", "%path_sort%", { { "" } }, "[%album%]", "[%album%]", CoverDisplay::Image, { { "[%date%]", { "%gp_size%", false } }, { "[Disc %discnumber%]" } } },
		{ "Stacked headers", "", { { "[%album artist%]" }, { "", {}, { "", false } }, { "[%album%]", {}, { "%gp_size%", true } } }, "", "[%genre%]", CoverDisplay::Text, { { "[Disc %discnumber%]", { "", true } } }, true },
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

// The second line has no name, the third counts more header lines than it has.
void AMalformedPresetLineIsSkippedAndTheRestIsKept() {
	const std::vector<GroupPreset> parsed = ParsePresets(
		"too\tfew\tfields\n\tsort\t1\tkey\ttext\t1\theader\nShort\tsort\t1\tkey\ttext\t2\theader\nGood\tsort\t1\tkey\ttext\t1\theader\tlabel\n");
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK(parsed[0].name == "Good");
	CHECK(parsed[0].coverDisplay == CoverDisplay::ImageAndText);
	CHECK(HeaderPatterns(parsed[0]) == std::vector<std::string>{ "header" });
	CHECK(LabelPatterns(parsed[0]) == std::vector<std::string>{ "label" });
}

// The view draws the first header line without asking whether there is one.
void APresetSavedWithoutAHeaderLineGetsAnEmptyOne() {
	const std::vector<GroupPreset> parsed = ParsePresets("Bare\tsort\t0\tkey\ttext\t0\tlabel\n");
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK(HeaderPatterns(parsed[0]) == std::vector<std::string>{ "" });
	CHECK(LabelPatterns(parsed[0]) == std::vector<std::string>{ "label" });
}

void APresetIsFoundByNameWhateverTheLetterCase() {
	const std::vector<GroupPreset> presets = DefaultGroupPresets();
	const std::optional<size_t> found = FindPresetByName(presets, "album / disc");
	CHECK(found.has_value());
	if (found) CHECK(presets[*found].name == "Album / Disc");
	CHECK(!FindPresetByName(presets, "Album / Dis").has_value());
	CHECK(!FindPresetByName(presets, "No such preset").has_value());
}

// Panels saved by older versions hold these names, in other letter case or with "Album + Disc" for "Album / Disc".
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

GroupPreset Shown(const std::string& name, CoverDisplay display, bool hideUniformLabels = false) {
	return { name, "s", { { "h" } }, "k", "c", display, {}, hideUniformLabels };
}

std::vector<GroupPreset> Named(const std::vector<std::string>& names) {
	std::vector<GroupPreset> presets;
	for (const std::string& name : names) presets.push_back(Shown(name, CoverDisplay::Image));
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

void EveryFlagOfAPresetSurvivesARoundTrip() {
	for (const CoverDisplay display : { CoverDisplay::Image, CoverDisplay::ImageAndText, CoverDisplay::Text, CoverDisplay::Nothing }) {
		for (const bool hideUniformLabels : { false, true }) {
			const GroupPreset preset = Shown("A", display, hideUniformLabels);
			const std::vector<GroupPreset> parsed = ParsePresets(SerializePresets({ preset }));
			CHECK(parsed.size() == 1);
			if (parsed.size() == 1) CheckSamePreset(parsed[0], preset);
		}
	}
}

// Presets are found whatever the letter case, and each name changes once.
void ARenamedPresetIsFoundUnderItsNewName() {
	const std::vector<std::pair<std::string, std::string>> renames = { { "One", "Two" }, { "Two", "One" }, { "Three", "three" } };
	CHECK(PresetNameNow("one", renames) == "Two");
	CHECK(PresetNameNow("Two", renames) == "One");
	CHECK(PresetNameNow("Three", renames) == "three");
	CHECK(PresetNameNow("Four", renames) == "Four");
}

void APresetThatIsGoneGivesTheFirst() {
	CHECK(PresetIndexNow(Named({ "A", "B", "C" }), "b", {}) == 1);
	CHECK(PresetIndexNow(Named({ "A", "New", "C" }), "B", { { "B", "New" } }) == 1);
	CHECK(PresetIndexNow(Named({ "A", "C" }), "B", {}) == 0);
	// A renamed one deleted by the same change, and another preset that took the old name.
	CHECK(PresetIndexNow(Named({ "A", "B" }), "B", { { "B", "New" } }) == 0);

	// The name kept from then on is the first preset's: a new preset under the old name is not taken for it.
	const std::vector<GroupPreset> without = Named({ "A", "C" });
	const std::string kept = without[PresetIndexNow(without, "B", {})].name;
	CHECK(PresetIndexNow(Named({ "C", "B", "A" }), kept, {}) == 2);
}

void TheDefaultPresetNameNamesADefaultPreset() {
	CHECK(FindPresetByName(DefaultGroupPresets(), kDefaultGroupPresetName).has_value());
}

// The line of preset "A" from Shown with these flags, saved with the default right end of its header line and no listed
// lines.
std::string SavedLine(int flags) {
	return "A\ts\t" + std::to_string(flags) + "\tk\tc\t1\th\t" + std::string(kDefaultRightEndPattern) + "\t1\t0\n";
}

// The same as saved with kPresetRightEnds, before each label had its own right end.
std::string SharedEndLine(int flags) {
	const std::string end = std::string(kDefaultRightEndPattern);
	return "A\ts\t" + std::to_string(flags) + "\tk\tc\t1\th\t" + end + "\t1\t" + end + "\t1\t0\n";
}

// The flag numbers are saved, so a change of their values must fail here. 1 and 2 are those of the old lists;
// 1024 marks the lines that carry the right end of each line.
void TheSavedFlagNumbersNeverChange() {
	CHECK(SerializePresets({ Shown("A", CoverDisplay::Image) }) == SavedLine(1024));
	CHECK(SerializePresets({ Shown("A", CoverDisplay::ImageAndText) }) == SavedLine(1025));
	CHECK(SerializePresets({ Shown("A", CoverDisplay::Image, true) }) == SavedLine(1026));
	CHECK(SerializePresets({ Shown("A", CoverDisplay::Text) }) == SavedLine(1033));
	CHECK(SerializePresets({ Shown("A", CoverDisplay::Text, true) }) == SavedLine(1035));
	CHECK(SerializePresets({ Shown("A", CoverDisplay::Nothing) }) == SavedLine(1032));
}

// The right end of each header line follows the header lines, before the listed lines.
void TheRightEndsOfTheHeaderLinesAreSavedInOrder() {
	GroupPreset preset = Shown("A", CoverDisplay::Image);
	preset.headerLines = { { "h", {}, { "e", true } }, { "i", {}, { "", false } } };
	preset.listedLines = { "x" };
	preset.labelLines = { { "l", { "f", false } } };
	const std::string saved = "A\ts\t1024\tk\tc\t2\th\ti\te\t1\t\t0\t1\tx\tl\tf\t0\n";
	CHECK(SerializePresets({ preset }) == saved);
	const std::vector<GroupPreset> parsed = ParsePresets(saved);
	CHECK(parsed.size() == 1);
	if (parsed.size() == 1) CheckSamePreset(parsed[0], preset);
}

// 4, hidden from the Groups menu, can stand in older lists and settings files. The menu lists every preset, and the
// preset saves again without the flag.
void TheOldHiddenFromMenuBitIsIgnored() {
	const std::vector<GroupPreset> parsed = ParsePresets(SharedEndLine(36) + SharedEndLine(47));
	CHECK(parsed.size() == 2);
	if (parsed.size() != 2) return;
	CHECK(parsed[0].coverDisplay == CoverDisplay::Image && !parsed[0].hideUniformLabels);
	CHECK(parsed[1].coverDisplay == CoverDisplay::Text && parsed[1].hideUniformLabels);
	CHECK(SerializePresets(parsed) == SavedLine(1024) + SavedLine(1035));
}

// Each header line and each label keeps its own right end, and the old settings do not change a line saved with them.
void TheRightEndsAndListedLinesSurviveARoundTrip() {
	GroupPreset preset = Shown("A", CoverDisplay::ImageAndText);
	preset.labelLines = { { "[%date%]", { "%gp_size%", true } }, { "[Disc %discnumber%]", { "", false } } };
	preset.headerLines = { { "h", {}, { "%gp_size%", false } }, { "i", {}, { "%gp_tracks%", true } }, { "j", {}, { "", false } } };
	preset.listedLines = { "[%artist%]", "@label" };
	const OldRightEnds old{ true, false, { { "A", { "[%date%]" } } } };
	const std::vector<GroupPreset> parsed = ParsePresets(SerializePresets({ preset }), old);
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CheckSamePreset(parsed[0], preset);
	CHECK(parsed[0].labelLines[0].end == (RightEnd{ "%gp_size%", true }));
	CHECK(parsed[0].labelLines[1].end == (RightEnd{ "", false }));
	CHECK((parsed[0].listedLines == std::vector<std::string>{ "[%artist%]", "@label" }));
}

// A line without 32 holds no right ends: they get the default text and show as the old setting says.
void ALineSavedBeforeTheRightEndsFollowsTheOldSetting() {
	const std::vector<GroupPreset> parsed = ParsePresets("A\ts\t1\tk\tc\t1\th\tlabel\n", OldRightEnds{ false, true });
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK((parsed[0].headerLines == std::vector<HeaderLine>{ { "h", {}, { kDefaultRightEndPattern, false } } }));
	CHECK(parsed[0].listedLines.empty());
	CHECK((parsed[0].labelLines == std::vector<LabelLine>{ { "label", { kDefaultRightEndPattern, true } } }));
}

// A line with 32 has one right end for its labels: every label line gets it, and a level hidden from the label rows'
// menu has it off. The hidden list names patterns of this preset only, whatever the letter case of its name.
void TheSharedLabelEndGoesToEveryLabelLine() {
	const std::string line = "A\ts\t32\tk\tc\t1\th\te\t1\tf\t1\t0\t[%date%]\t[Disc %discnumber%]\n";
	const OldRightEnds old{ true, true, { { "a", { "[Disc %discnumber%]" } }, { "B", { "[%date%]" } } } };
	const std::vector<GroupPreset> parsed = ParsePresets(line, old);
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK((parsed[0].headerLines == std::vector<HeaderLine>{ { "h", {}, { "e", true } } }));
	CHECK((parsed[0].labelLines == std::vector<LabelLine>{ { "[%date%]", { "f", true } }, { "[Disc %discnumber%]", { "f", false } } }));
	// Off for the group: off on every line, the hidden ones too.
	const std::vector<GroupPreset> off = ParsePresets("A\ts\t32\tk\tc\t1\th\te\t1\tf\t0\t0\t[%date%]\t[Disc %discnumber%]\n", old);
	CHECK(off.size() == 1 && !off[0].labelLines[0].end.shown && !off[0].labelLines[1].end.shown);
	CHECK(off.size() == 1 && off[0].labelLines[1].end.pattern == "f");
	// Saved once, the line reads the same whatever the old settings say, so reading it again changes nothing.
	const std::vector<GroupPreset> again = ParsePresets(SerializePresets(parsed), OldRightEnds{ false, false });
	CHECK(again == parsed);
	CHECK(SerializePresets(again) == SerializePresets(parsed));
}

// The first line is cut after its header, the second counts more listed lines than it has, the third a negative
// number of them.
void ALineWithBrokenRightEndsIsSkippedAndTheRestIsKept() {
	const std::vector<GroupPreset> parsed = ParsePresets("Cut\ts\t32\tk\tc\t1\th\te\t1\n"
		"Short\ts\t32\tk\tc\t1\th\te\t1\te\t1\t3\tx\n"
		"Bad\ts\t32\tk\tc\t1\th\te\t1\te\t1\t-1\tx\n"
		"Good\ts\t32\tk\tc\t1\th\te\t0\tf\t1\t1\tx\tlabel\n");
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK(parsed[0].name == "Good");
	CHECK((parsed[0].headerLines == std::vector<HeaderLine>{ { "h", {}, { "e", false } } }));
	CHECK(parsed[0].listedLines == std::vector<std::string>{ "x" });
	CHECK((parsed[0].labelLines == std::vector<LabelLine>{ { "label", { "f", true } } }));
	// With 256 every label is three fields; a line whose labels are not is skipped.
	const std::vector<GroupPreset> lineEnds = ParsePresets("Cut\ts\t256\tk\tc\t1\th\te\t1\t0\tlabel\tf\n"
		"Good\ts\t256\tk\tc\t1\th\te\t1\t0\tlabel\tf\t0\n");
	CHECK(lineEnds.size() == 1 && lineEnds[0].name == "Good");
	CHECK((lineEnds.size() == 1 && lineEnds[0].labelLines == std::vector<LabelLine>{ { "label", { "f", false } } }));
	// With 1024 every header line has a right end; a line with fewer is skipped.
	const std::vector<GroupPreset> headerEnds = ParsePresets("Cut\ts\t1024\tk\tc\t2\th\ti\te\t1\t0\n"
		"Good\ts\t1024\tk\tc\t2\th\ti\te\t1\tf\t1\t0\n");
	CHECK(headerEnds.size() == 1 && headerEnds[0].name == "Good");
}

// Only lists saved by test builds hold 16. It is ignored, and the preset saves again without it.
void TheUnshippedBit16IsIgnored() {
	const std::vector<GroupPreset> parsed = ParsePresets("A\ts\t18\tk\tc\t1\th\n");
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK(parsed[0].hideUniformLabels && parsed[0].coverDisplay == CoverDisplay::Image);
	CHECK(SerializePresets(parsed) == SavedLine(1026));
}

// A hidden picture without the text flag: no cover place, only the headers and labels.
void AHiddenPictureWithoutTextShowsNoCover() {
	const std::vector<GroupPreset> parsed = ParsePresets("A\ts\t8\tk\tc\t1\th\n");
	CHECK(parsed.size() == 1);
	if (parsed.size() == 1) CHECK(parsed[0].coverDisplay == CoverDisplay::Nothing);
	CHECK(!ShowsCoverImage(CoverDisplay::Nothing));
	CHECK(!ShowsCoverText(CoverDisplay::Nothing));
}

// The "None" mark stands in for a preset name in a playlist property, so no preset may take it.
void NoPresetCanTakeTheNoneMark() {
	const PresetNameCheck check = CheckPresetNames(Named({ "Album", kUngroupedPresetMark }));
	CHECK(check.problem == PresetNameProblem::Empty);
	CHECK(check.index == 1);
	const std::string text = std::string(kUngroupedPresetMark) + "\ts\t0\tk\tc\t1\th\nGood\ts\t0\tk\tc\t1\th\n";
	const std::vector<GroupPreset> parsed = ParsePresets(text);
	CHECK(parsed.size() == 1);
	if (parsed.size() == 1) CHECK(parsed[0].name == "Good");
}

// A list never saved shows the shipped presets with the right ends the track summary setting asked for, and without
// it on the label levels hidden from the label rows' menu.
void TheDefaultPresetsFollowTheOldTrackSummary() {
	for (const GroupPreset& preset : DefaultGroupPresets(OldRightEnds{ false, true })) {
		CHECK(preset.headerLines.size() == 1 && preset.headerLines[0].end == (RightEnd{ kDefaultRightEndPattern, false }));
		for (const LabelLine& line : preset.labelLines) CHECK(line.end == RightEnd{});
	}
	for (const GroupPreset& preset : DefaultGroupPresets(OldRightEnds{ true, false })) {
		CHECK(preset.headerLines[0].end == RightEnd{});
		for (const LabelLine& line : preset.labelLines) CHECK(!line.end.shown && line.end.pattern == kDefaultRightEndPattern);
	}
	CHECK(SerializePresets(DefaultGroupPresets(OldRightEnds{})) == SerializePresets(DefaultGroupPresets()));
	const OldRightEnds hidden{ true, true, { { "Artist / Cover / Album", { "[Disc %discnumber%]" } } } };
	for (const GroupPreset& preset : DefaultGroupPresets(hidden)) {
		for (const LabelLine& line : preset.labelLines) {
			CHECK(line.end.shown == (preset.name != "Artist / Cover / Album" || line.pattern != "[Disc %discnumber%]"));
		}
	}
}

void HeaderLineStylesSurviveARoundTrip() {
	GroupPreset preset = Shown("A", CoverDisplay::Image);
	preset.headerLines = { { "[%album artist%]", { kLargeHeaderLinePercent, true } }, { "[%album%]", { kSmallHeaderLinePercent, false } }, { "[%date%]" } };
	preset.labelLines = { { "[Disc %discnumber%]" } };
	const std::string saved = SerializePresets({ preset });
	CHECK(saved.find("\tlarge bold\tsmall\t\t[Disc %discnumber%]\t" + std::string(kDefaultRightEndPattern) + "\t1\n") != std::string::npos);
	const std::vector<GroupPreset> parsed = ParsePresets(saved);
	CHECK(parsed.size() == 1);
	if (parsed.size() == 1) CheckSamePreset(parsed[0], preset);
}

// So a version that knows no styles still reads such a preset.
void PlainHeaderLinesSaveWithoutStyles() {
	CHECK(SerializePresets({ Shown("A", CoverDisplay::Image) }) == SavedLine(1024));
	GroupPreset bold = Shown("A", CoverDisplay::Image);
	bold.headerLines[0].style.bold = true;
	CHECK(SerializePresets({ bold }).find("\t1088\t") != std::string::npos);
}

// A word it does not know makes that line plain; a line with too few fields for its styles has plain lines.
void ADamagedHeaderStyleReadsAsPlain() {
	const std::string end = std::string(kDefaultRightEndPattern);
	const std::string rightEnds = "\t" + end + "\t1\t" + end + "\t1\t0";
	const std::vector<GroupPreset> parsed = ParsePresets("A\ts\t96\tk\tc\t2\th\ti" + rightEnds + "\thuge\tbold small\tlabel\n"
		"B\ts\t96\tk\tc\t2\th\ti" + rightEnds + "\tbold\n");
	CHECK(parsed.size() == 2);
	if (parsed.size() != 2) return;
	CHECK(parsed[0].headerLines[0].style.IsPlain());
	CHECK(parsed[0].headerLines[1].style == (HeaderLineStyle{ kSmallHeaderLinePercent, true }));
	CHECK(LabelPatterns(parsed[0]) == std::vector<std::string>{ "label" });
	CHECK(parsed[1].headerLines[0].style.IsPlain() && parsed[1].headerLines[1].style.IsPlain());
	CHECK(StyleOfText("large large").IsPlain());
	CHECK(StyleOfText("").IsPlain());
	CHECK(StyleOfText("90% large").IsPlain());
	CHECK(StyleOfText("9x%").IsPlain());
	CHECK(StyleOfText("%").IsPlain());
}

// The two sizes 0.12 knows are saved as the words it reads; another size is saved as its number, and a number outside
// the sizes a line takes reads as the nearest one.
void HeaderLineSizesSaveAsWordsOrNumbers() {
	CHECK(StyleText({ kSmallHeaderLinePercent, false }) == "small");
	CHECK(StyleText({ kLargeHeaderLinePercent, true }) == "large bold");
	CHECK(StyleText({ kNormalHeaderLinePercent, true }) == "bold");
	CHECK(StyleText({ 90, false }) == "90%");
	CHECK(StyleText({ 150, true }) == "150% bold");
	CHECK(StyleOfText("90%") == (HeaderLineStyle{ 90, false }));
	CHECK(StyleOfText("bold 150%") == (HeaderLineStyle{ 150, true }));
	CHECK(StyleOfText("10%") == (HeaderLineStyle{ kMinHeaderLinePercent, false }));
	CHECK(StyleOfText("999%") == (HeaderLineStyle{ kMaxHeaderLinePercent, false }));
	for (int percent = kMinHeaderLinePercent; percent <= kMaxHeaderLinePercent; ++percent) {
		const HeaderLineStyle style{ percent, percent % 2 == 0 };
		CHECK(StyleOfText(StyleText(style)) == style);
	}
}

void HeaderLineSizesArePercentsOfTheHeaderFont() {
	CHECK(HeaderLineFontHeight(-15, kNormalHeaderLinePercent, 96) == -15);
	CHECK(HeaderLineFontHeight(-15, kSmallHeaderLinePercent, 96) == -12);
	CHECK(HeaderLineFontHeight(-15, kLargeHeaderLinePercent, 96) == -20);
	CHECK(HeaderLineFontHeight(20, kLargeHeaderLinePercent, 96) == 26);
	// Never below about 8 points, at the screen's DPI, nor above the header font.
	CHECK(HeaderLineFontHeight(-12, kSmallHeaderLinePercent, 96) == -11);
	CHECK(HeaderLineFontHeight(-12, kSmallHeaderLinePercent, 144) == -12);
	CHECK(HeaderLineFontHeight(-10, kSmallHeaderLinePercent, 96) == -10);
	CHECK(HeaderLineFontHeight(-30, kSmallHeaderLinePercent, 192) == -24);
	CHECK(HeaderLineFontHeight(0, kLargeHeaderLinePercent, 96) == 0);
	CHECK(HeaderLineFontHeight(-20, 90, 96) == -18);
	CHECK(HeaderLineFontHeight(-20, 50, 96) == -11);
	CHECK(HeaderLineFontHeight(-20, 200, 96) == -40);
	CHECK(HeaderLineFontWeight(400, true) == 700);
	CHECK(HeaderLineFontWeight(800, true) == 800);
	CHECK(HeaderLineFontWeight(400, false) == 400);
}

// The names and ticks stand before the labels, with styles or without. A preset with every line shown and none named is
// saved without them (no flag 128), so an older version still reads it.
void CoverLineNamesSurviveARoundTrip() {
	GroupPreset preset = Shown("A", CoverDisplay::ImageAndText);
	preset.coverPattern = "[%date%]|[%label%]|[%artist%]";
	preset.coverLines = { { "@date" }, { "Record label" }, { "", false } };
	preset.labelLines = { { "[Disc %discnumber%]" } };
	for (const bool styled : { false, true }) {
		preset.headerLines[0].style.bold = styled;
		const std::string saved = SerializePresets({ preset });
		CHECK(saved.find(std::string("\t") + std::to_string(1024 + 1 + (styled ? 64 : 0) + 128) + "\t") != std::string::npos);
		const std::vector<GroupPreset> parsed = ParsePresets(saved);
		CHECK(parsed.size() == 1);
		if (parsed.size() == 1) CheckSamePreset(parsed[0], preset);
	}
	CHECK(SerializePresets({ Shown("A", CoverDisplay::ImageAndText) }) == SavedLine(1025));
	// Too few fields for the lines it counts: the lines have no names and show, the fields are labels.
	const std::string end = std::string(kDefaultRightEndPattern);
	const std::vector<GroupPreset> damaged = ParsePresets("A\ts\t161\tk\tc\t1\th\t" + end + "\t1\t" + end + "\t1\t0\t3\tx\t1\n");
	CHECK(damaged.size() == 1 && damaged[0].coverLines.empty());
	// Lines past the end that have no name and show are not kept, so a preset with the same lines is the same.
	const std::vector<GroupPreset> trimmed = ParsePresets("A\ts\t161\tk\tc\t1\th\t" + end + "\t1\t" + end + "\t1\t0\t2\tYear\t1\t\t1\n");
	CHECK(trimmed.size() == 1 && trimmed[0].coverLines == std::vector<CoverLineInfo>{ { "Year" } } && trimmed[0].labelLines.empty());
}

// The preset editor's Esc closes the window only while the preset is as it opened, every part of it compared.
void APresetIsTheSameOnlyWithEveryPartTheSame() {
	const GroupPreset opened = DefaultGroupPresets()[0];
	CHECK(opened == DefaultGroupPresets()[0]);
	GroupPreset edited = opened;
	edited.name += " 2";
	CHECK(edited != opened);
	edited = opened;
	edited.sortPattern = "%title%";
	CHECK(edited != opened);
	edited = opened;
	edited.headerLines[0].style.bold = true;
	CHECK(edited != opened);
	edited = opened;
	edited.labelLines[0].end.shown = false;
	CHECK(edited != opened);
	edited = opened;
	edited.headerLines[0].end.shown = false;
	CHECK(edited != opened);
	edited = opened;
	edited.listedLines.push_back("[%genre%]");
	CHECK(edited != opened);
	edited = opened;
	edited.coverLines = { { "Year" } };
	CHECK(edited != opened);
}

} // namespace

void RunGroupPresetTests() {
	APresetIsTheSameOnlyWithEveryPartTheSame();
	TheDefaultPresetsFollowTheOldTrackSummary();
	APresetListSurvivesSerializeAndParse();
	TheDefaultPresetsSurviveARoundTrip();
	AMalformedPresetLineIsSkippedAndTheRestIsKept();
	APresetSavedWithoutAHeaderLineGetsAnEmptyOne();
	APresetIsFoundByNameWhateverTheLetterCase();
	ARenamedPresetIsFoundUnderItsNewName();
	APresetThatIsGoneGivesTheFirst();
	EveryOldPresetNameStillFindsItsPreset();
	TheDefaultPresetsRunFromArtistToAlbum();
	DistinctPresetNamesPassTheNameCheck();
	AnEmptyOrBlankPresetNameIsReported();
	PresetNamesThatDifferOnlyInLetterCaseAreDuplicates();
	TheDefaultPresetNameNamesADefaultPreset();
	EveryFlagOfAPresetSurvivesARoundTrip();
	TheSavedFlagNumbersNeverChange();
	TheRightEndsOfTheHeaderLinesAreSavedInOrder();
	TheOldHiddenFromMenuBitIsIgnored();
	TheRightEndsAndListedLinesSurviveARoundTrip();
	ALineSavedBeforeTheRightEndsFollowsTheOldSetting();
	TheSharedLabelEndGoesToEveryLabelLine();
	ALineWithBrokenRightEndsIsSkippedAndTheRestIsKept();
	TheUnshippedBit16IsIgnored();
	AHiddenPictureWithoutTextShowsNoCover();
	NoPresetCanTakeTheNoneMark();
	HeaderLineStylesSurviveARoundTrip();
	PlainHeaderLinesSaveWithoutStyles();
	ADamagedHeaderStyleReadsAsPlain();
	HeaderLineSizesSaveAsWordsOrNumbers();
	HeaderLineSizesArePercentsOfTheHeaderFont();
	CoverLineNamesSurviveARoundTrip();
}
