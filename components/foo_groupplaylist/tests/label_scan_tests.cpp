#include "check.h"

#include <string>
#include <vector>

#include "preset_editor/label_scan.h"

namespace {

using K = PresetLineKind;

GroupPreset Preset() {
	GroupPreset preset = PlainGroupPreset();
	preset.name = "P";
	preset.headerLines = { { "[%album artist%]" } };
	preset.coverKeyPattern = "[%album%]";
	preset.coverPattern = "[%date%]";
	preset.coverDisplay = CoverDisplay::ImageAndText;
	preset.labelLines = { { "[Disc %discnumber%]" } };
	return preset;
}

std::vector<PresetLine> Lines() {
	return { { K::Header, "[%album artist%]" }, { K::CoverKey, "[%album%]" }, { K::CoverText, "[%date%]", true }, { K::Label, "[Disc %discnumber%]" }, { K::Sort, "%path_sort%" } };
}

// The key changes with whatever moves a group, a cover or a label row, so an answer found for other patterns or another
// setting never comes back; the name and the sort order do not change it.
void TheKeyFollowsWhatDecidesTheLabelRows() {
	const std::string key = LabelScanKey(Preset(), Lines());
	CHECK(key == LabelScanKey(Preset(), Lines()));

	GroupPreset renamed = Preset();
	renamed.name = "Q";
	renamed.sortPattern = "%title%";
	std::vector<PresetLine> sorted = Lines();
	sorted[4].pattern = "%title%";
	CHECK(LabelScanKey(renamed, sorted) == key);

	GroupPreset textHidden = Preset();
	textHidden.coverDisplay = CoverDisplay::Image;
	CHECK(LabelScanKey(textHidden, Lines()) != key);
	GroupPreset hideUniform = Preset();
	hideUniform.hideUniformLabels = !hideUniform.hideUniformLabels;
	CHECK(LabelScanKey(hideUniform, Lines()) != key);
	GroupPreset otherKey = Preset();
	otherKey.coverKeyPattern = "[%date%]";
	CHECK(LabelScanKey(otherKey, Lines()) != key);
	GroupPreset otherHeader = Preset();
	otherHeader.headerLines = { { "[%album%]" } };
	CHECK(LabelScanKey(otherHeader, Lines()) != key);

	std::vector<PresetLine> unticked = Lines();
	unticked[2].shown = false;
	CHECK(LabelScanKey(Preset(), unticked) != key);
	std::vector<PresetLine> otherLabel = Lines();
	otherLabel[3].pattern = "[%discnumber%]";
	CHECK(LabelScanKey(Preset(), otherLabel) != key);
	// A label line and a cover line with the same pattern are told apart.
	std::vector<PresetLine> moved = Lines();
	moved[3] = { K::CoverText, "[Disc %discnumber%]", true };
	CHECK(LabelScanKey(Preset(), moved) != key);
}

void ALabelRowShowsWhereALevelHasText() {
	GroupModel model;
	const std::vector<GroupModel::Keys> noText = { { "", "", "" } };
	model.Rebuild({ "a", "a", "a" }, { "x", "x", "x" }, noText);
	CHECK(model.LabelLineCount() == 0);
	const std::vector<GroupModel::Keys> discs = { { "Disc 1", "Disc 1", "Disc 2" } };
	model.Rebuild({ "a", "a", "a" }, { "x", "x", "x" }, discs);
	CHECK(model.LabelLineCount() == 2);
	// One disc for the whole album, hidden as uniform.
	const std::vector<GroupModel::Keys> oneDisc = { { "Disc 1", "Disc 1", "Disc 1" } };
	model.Rebuild({ "a", "a", "a" }, { "x", "x", "x" }, oneDisc, true);
	CHECK(model.LabelLineCount() == 0);
}

void AnswersAreKeptByKeyUntilCleared() {
	LabelScanAnswers answers;
	CHECK(!answers.Find("a").has_value());
	answers.Keep("a", false);
	answers.Keep("b", true);
	CHECK(answers.Find("a") == std::optional<bool>(false));
	CHECK(answers.Find("b") == std::optional<bool>(true));
	answers.Clear();
	CHECK(!answers.Find("a").has_value() && !answers.Find("b").has_value());
}

void OnlyAChangeToAScannedTrackCounts() {
	const std::vector<int> scanned = { 2, 5, 9, 14 };
	CHECK(SortedListsShare(scanned, std::vector<int>{ 9 }));
	CHECK(SortedListsShare(scanned, std::vector<int>{ 1, 3, 14, 20 }));
	CHECK(!SortedListsShare(scanned, std::vector<int>{ 1, 3, 6, 15 }));
	CHECK(!SortedListsShare(scanned, std::vector<int>{}));
	CHECK(!SortedListsShare(std::vector<int>{}, std::vector<int>{ 2 }));
}

} // namespace

void RunLabelScanTests() {
	TheKeyFollowsWhatDecidesTheLabelRows();
	ALabelRowShowsWhereALevelHasText();
	AnswersAreKeptByKeyUntilCleared();
	OnlyAChangeToAScannedTrackCounts();
}
