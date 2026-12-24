#include "check.h"

#include <string>
#include <vector>

#include "preset_editor/preset_lines.h"

namespace {

using K = PresetLineKind;
using Entries = std::vector<std::string>;

// Its lines: 0 a header, 1 its right end, 2 a header, 3 its right end, 4 cover key, 5 6 7 info lines, 8 label, 9 its right
// end, 10 sort.
GroupPreset Sample() {
	GroupPreset preset = PlainGroupPreset();
	preset.headerLines = { { "[%album artist%]" }, { "[%album%]" } };
	preset.coverKeyPattern = "[%album%]";
	preset.coverPattern = "[%artist%]|Year [%date%]|";
	preset.coverDisplay = CoverDisplay::ImageAndText;
	preset.labelLines = { { "[Disc %discnumber%]" } };
	return preset;
}

std::vector<K> Kinds(const std::vector<PresetLine>& lines) {
	std::vector<K> kinds;
	for (const PresetLine& line : lines) kinds.push_back(line.kind);
	return kinds;
}

std::vector<std::string> Patterns(const std::vector<PresetLine>& lines, K kind) {
	std::vector<std::string> patterns;
	for (const PresetLine& line : lines) {
		if (line.kind == kind) patterns.push_back(line.pattern + (line.shown ? "" : " (hidden)"));
	}
	return patterns;
}

// The info lines are the cover text cut at each | , as the panel cuts it.
void APresetBecomesLinesAndBack() {
	const GroupPreset preset = Sample();
	const std::vector<PresetLine> lines = LinesOfPreset(preset);
	CHECK(Kinds(lines) == std::vector<K>({ K::Header, K::HeaderEnd, K::Header, K::HeaderEnd, K::CoverKey, K::CoverText, K::CoverText, K::CoverText, K::Label, K::LabelEnd, K::Sort }));
	CHECK(Patterns(lines, K::Sort) == Entries({ preset.sortPattern }));
	CHECK(!CanRemoveLine(lines, 10));
	CHECK(Patterns(lines, K::CoverText) == Entries({ "[%artist%]", "Year [%date%]", "" }));
	CHECK(SerializePresets({ PresetWithLines(preset, lines) }) == SerializePresets({ preset }));
	CHECK(PresetWithLines(preset, lines).coverLines.empty());

	GroupPreset plain = PlainGroupPreset();
	plain.coverPattern.clear();
	const std::vector<PresetLine> plainLines = LinesOfPreset(plain);
	CHECK(CountOfKind(plainLines, K::CoverText) == 0u);
	CHECK(PresetWithLines(plain, plainLines).coverPattern.empty());
}

void NamesAndTicksStayWithTheirLines() {
	GroupPreset preset = Sample();
	preset.coverLines = { { "", false }, { "@date" } };
	std::vector<PresetLine> lines = LinesOfPreset(preset);
	CHECK(Patterns(lines, K::CoverText) == Entries({ "[%artist%] (hidden)", "Year [%date%]", "" }));
	CHECK(lines[6].name == "@date" && lines[5].name.empty());
	CHECK(PresetWithLines(preset, lines) == preset);
	// Moved, a line takes its name and tick along.
	std::swap(lines[5], lines[6]);
	CHECK((PresetWithLines(preset, lines).coverLines == std::vector<CoverLineInfo>{ { "@date" }, { "", false } }));
}

// A hidden line stays in the cover text and leaves the panel; with every line unticked the display shows no text, and
// the lines are kept shown, to show as they were once the text is ticked again.
void HidingALineKeepsItInThePreset() {
	std::vector<PresetLine> lines = LinesOfPreset(Sample());
	lines[5].shown = false;
	const GroupPreset saved = PresetWithLines(Sample(), lines);
	CHECK(saved.coverPattern == Sample().coverPattern);
	CHECK((saved.coverLines == std::vector<CoverLineInfo>{ { "", false } }));
	CHECK(ResolveCoverLines(saved).lines.size() == 2u);
	for (PresetLine& line : lines) line.shown = false;
	CHECK(PresetWithLines(Sample(), lines).coverLines.empty());
}

// One header line stays even when it is empty, and an empty cover text line is a row of its own.
void EmptyLinesAreLeftOut() {
	const std::vector<PresetLine> lines = { { K::Header, "" }, { K::CoverKey, "" }, { K::CoverText, "" }, { K::CoverText, "x" }, { K::Label, "" } };
	const GroupPreset preset = PresetWithLines(PlainGroupPreset(), lines);
	CHECK(HeaderPatterns(preset) == Entries({ "" }));
	CHECK(preset.labelLines.empty());
	CHECK(preset.coverPattern == "|x");
}

void NewLinesGoAtTheEndOfTheirKind() {
	const std::vector<PresetLine> lines = LinesOfPreset(Sample());
	// After the right end of the last header or label line.
	CHECK(PlaceForNewLine(lines, K::Header) == 4u);
	CHECK(PlaceForNewLine(lines, K::CoverText) == 8u);
	CHECK(PlaceForNewLine(lines, K::Label) == 10u);
	const std::vector<PresetLine> few = { { K::Header, "" }, { K::CoverKey, "" } };
	CHECK(PlaceForNewLine(few, K::CoverText) == 2u);
	CHECK(PlaceForNewLine(few, K::Label) == 2u);
}

void SomeLinesStay() {
	std::vector<PresetLine> lines = LinesOfPreset(Sample());
	CHECK(CanRemoveLine(lines, 0));
	CHECK(!CanRemoveLine(lines, 1));
	CHECK(CanRemoveLine(lines, 2));
	CHECK(!CanRemoveLine(lines, 3));
	CHECK(!CanRemoveLine(lines, 4));
	CHECK(CanRemoveLine(lines, 5));
	CHECK(CanRemoveLine(lines, 8));
	CHECK(!CanRemoveLine(lines, 9));
	CHECK(!CanRemoveLine(lines, 99));
	CHECK(CanHideLine(lines, 5));
	CHECK(CanHideLine(lines, 1));
	CHECK(CanHideLine(lines, 3));
	CHECK(CanHideLine(lines, 9));
	CHECK(!CanHideLine(lines, 0));
	lines[5].shown = false;
	lines[6].shown = false;
	// The last shown info line can go too: the picture's tick decides what the cover shows then.
	CHECK(CanHideLine(lines, 7));
	CHECK(CanHideLine(lines, 5));
	lines.erase(lines.begin(), lines.begin() + 2);
	CHECK(!CanRemoveLine(lines, 0));
	CHECK(NumberAmongItsKind(LinesOfPreset(Sample()), 6) == 2u);
	CHECK(NumberAmongItsKind(LinesOfPreset(Sample()), 2) == 2u);
}

// Sample's lines with one removed as the editor removes it, with its right end.
std::vector<PresetLine> SampleWithout(size_t removed) {
	std::vector<PresetLine> lines = LinesOfPreset(Sample());
	const size_t count = LinesMovedWith(lines, removed);
	lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(removed), lines.begin() + static_cast<std::ptrdiff_t>(removed + count));
	return lines;
}

void RemovingTheOpenLineOpensItsNeighbour() {
	// A line in the middle: the one that moved up into its place.
	CHECK(LineOpenAfterRemoving(SampleWithout(6), 6, K::CoverText) == 6u);
	CHECK(LineOpenAfterRemoving(SampleWithout(0), 0, K::Header) == 0u);
	// The last of its kind: the one above, never a line of the next kind or the right end above.
	CHECK(LineOpenAfterRemoving(SampleWithout(7), 7, K::CoverText) == 6u);
	CHECK(LineOpenAfterRemoving(SampleWithout(2), 2, K::Header) == 0u);
	// The only one of its kind: none, and never the cover key above the info lines.
	CHECK(LineOpenAfterRemoving(SampleWithout(8), 8, K::Label) == SIZE_MAX);
	std::vector<PresetLine> oneInfoLine = SampleWithout(7);
	oneInfoLine.erase(oneInfoLine.begin() + 6);
	oneInfoLine.erase(oneInfoLine.begin() + 5);
	CHECK(LineOpenAfterRemoving(oneInfoLine, 5, K::CoverText) == SIZE_MAX);
}

// Sample with two label levels, each with a right end of its own: 8 "A", 9 its right end, 10 "B", 11 its right end,
// 12 sort.
GroupPreset TwoLabels() {
	GroupPreset preset = Sample();
	preset.labelLines = { { "A", { "a", true } }, { "B", { "b", false } } };
	return preset;
}

// A line moves among the lines of its kind, or to just after the last of them; a header or label line takes its right end
// along, and the right ends never move by themselves.
void LinesMoveWithinTheirKind() {
	const std::vector<PresetLine> lines = LinesOfPreset(TwoLabels());
	CHECK(CanMoveLine(lines, 2, 0));
	CHECK(CanMoveLine(lines, 0, 4));
	CHECK(!CanMoveLine(lines, 0, 1));
	CHECK(!CanMoveLine(lines, 0, 2));
	CHECK(!CanMoveLine(lines, 0, 3));
	CHECK(!CanMoveLine(lines, 1, 0));
	CHECK(!CanMoveLine(lines, 3, 0));
	CHECK(!CanMoveLine(lines, 4, 5));
	CHECK(CanMoveLine(lines, 7, 5));
	CHECK(CanMoveLine(lines, 5, 8));
	CHECK(!CanMoveLine(lines, 5, 9));
	CHECK(CanMoveLine(lines, 10, 8));
	CHECK(CanMoveLine(lines, 8, 12));
	CHECK(!CanMoveLine(lines, 8, 10));
	CHECK(!CanMoveLine(lines, 8, 9));
	CHECK(!CanMoveLine(lines, 9, 11));
	CHECK(!CanMoveLine(lines, 8, 5));
	CHECK(LinesMovedWith(lines, 0) == 2u && LinesMovedWith(lines, 8) == 2u && LinesMovedWith(lines, 9) == 1u && LinesMovedWith(lines, 5) == 1u);

	std::vector<PresetLine> moved = lines;
	MoveItems(moved, 8, LinesMovedWith(moved, 8), 12);
	CHECK((PresetWithLines(TwoLabels(), moved).labelLines == std::vector<LabelLine>{ { "B", { "b", false } }, { "A", { "a", true } } }));
	std::vector<int> items = { 0, 1, 2, 3, 4 };
	MoveItems(items, 3, 2, 0);
	CHECK(items == std::vector<int>({ 3, 4, 0, 1, 2 }));
	MoveItems(items, 0, 1, 5);
	CHECK(items == std::vector<int>({ 4, 0, 1, 2, 3 }));
	// Onto itself, or past the end: nothing moves.
	MoveItems(items, 1, 2, 2);
	MoveItems(items, 4, 2, 0);
	CHECK(items == std::vector<int>({ 4, 0, 1, 2, 3 }));
}

// They are read from the preset and saved back, shown or not, each in its line's row.
void RightEndsAreLines() {
	GroupPreset preset = TwoLabels();
	preset.headerLines[0].end = { "[%gp_size%]", false };
	preset.headerLines[1].end = { "second", true };
	std::vector<PresetLine> lines = LinesOfPreset(preset);
	CHECK(Patterns(lines, K::HeaderEnd) == Entries({ "[%gp_size%] (hidden)", "second" }));
	CHECK(Patterns(lines, K::LabelEnd) == Entries({ "a", "b (hidden)" }));
	CHECK(PresetWithLines(preset, lines) == preset);
	lines[1].shown = true;
	lines[1].pattern = "%gp_tracks%";
	lines[3].shown = false;
	lines[9].shown = false;
	lines[11].pattern = "";
	const GroupPreset edited = PresetWithLines(preset, lines);
	CHECK((edited.headerLines == std::vector<HeaderLine>{ { "[%album artist%]", {}, { "%gp_tracks%", true } }, { "[%album%]", {}, { "second", false } } }));
	CHECK((edited.labelLines == std::vector<LabelLine>{ { "A", { "a", false } }, { "B", { "", false } } }));
	// They do not count among the header and label lines.
	CHECK(CountOfKind(lines, K::Header) == 2u && CountOfKind(lines, K::Label) == 2u);
	CHECK(RightEndOf(lines, 0) == 1u && RightEndOf(lines, 2) == 3u);
	CHECK(RightEndOf(lines, 8) == 9u && RightEndOf(lines, 10) == 11u);
	CHECK(RightEndOf(lines, 1) == SIZE_MAX && RightEndOf(lines, 5) == SIZE_MAX && RightEndOf(lines, 9) == SIZE_MAX && RightEndOf(lines, 99) == SIZE_MAX);
	CHECK(RowOfLine(lines, 1) == 0u && RowOfLine(lines, 3) == 2u && RowOfLine(lines, 9) == 8u && RowOfLine(lines, 11) == 10u && RowOfLine(lines, 6) == 6u);
	// An empty label line is left out with its right end.
	lines[8].pattern.clear();
	CHECK((PresetWithLines(preset, lines).labelLines == std::vector<LabelLine>{ { "B", { "", false } } }));
}

void AHeaderLineTakesItsRightEndAlong() {
	const HeaderLine artist{ "[%album artist%]", {}, { "a", true } };
	const HeaderLine album{ "[%album%]", {}, { "b", false } };
	GroupPreset preset = Sample();
	preset.headerLines = { artist, album };
	const std::vector<PresetLine> lines = LinesOfPreset(preset);

	std::vector<PresetLine> moved = lines;
	MoveItems(moved, 2, LinesMovedWith(moved, 2), 0);
	CHECK((PresetWithLines(preset, moved).headerLines == std::vector<HeaderLine>{ album, artist }));

	std::vector<PresetLine> removed = lines;
	removed.erase(removed.begin(), removed.begin() + static_cast<std::ptrdiff_t>(LinesMovedWith(removed, 0)));
	CHECK(PresetWithLines(preset, removed).headerLines == std::vector<HeaderLine>{ album });

	std::vector<PresetLine> added = lines;
	const std::vector<PresetLine> line = NewLinesOfKind(K::Header);
	added.insert(added.begin() + static_cast<std::ptrdiff_t>(PlaceForNewLine(added, K::Header)), line.begin(), line.end());
	added[4].pattern = "[%date%]";
	CHECK((PresetWithLines(preset, added).headerLines == std::vector<HeaderLine>{ artist, album, { "[%date%]", {}, { "", false } } }));

	// An emptied line is left out with its right end; with every header line empty, one stays, with the first one's.
	std::vector<PresetLine> emptied = lines;
	emptied[0].pattern.clear();
	CHECK(PresetWithLines(preset, emptied).headerLines == std::vector<HeaderLine>{ album });
	emptied[2].pattern.clear();
	CHECK((PresetWithLines(preset, emptied).headerLines == std::vector<HeaderLine>{ { "", {}, { "a", true } } }));
}

void ANewLineStartsWithItsRightEndOff() {
	for (const auto& [kind, endKind] : { std::pair(K::Header, K::HeaderEnd), std::pair(K::Label, K::LabelEnd) }) {
		const std::vector<PresetLine> added = NewLinesOfKind(kind);
		CHECK(Kinds(added) == std::vector<K>({ kind, endKind }));
		CHECK(added.size() == 2u && added[0].shown && added[1].pattern.empty() && !added[1].shown);
	}
	CHECK(Kinds(NewLinesOfKind(K::CoverText)) == std::vector<K>({ K::CoverText }));
}

void ARightEndNeedsSomethingInItsLine() {
	std::vector<PresetLine> lines = { { K::Header, "%album%" }, { K::HeaderEnd, "%date%", true }, { K::Label, "" }, { K::LabelEnd, "%genre%", true } };
	CHECK(!RightEndHasNoLine(lines, 1) && RightEndHasNoLine(lines, 3));
	CHECK(!RightEndHasNoLine(lines, 0) && !RightEndHasNoLine(lines, 2) && !RightEndHasNoLine(lines, 99));
	// The preset leaves such a line out with its right end.
	CHECK(PresetWithLines({}, lines).labelLines.empty());
	// With no header line left, the preset keeps the first one's right end on a line without text.
	lines[0].pattern.clear();
	CHECK(!RightEndHasNoLine(lines, 1));
	CHECK(PresetWithLines({}, lines).headerLines.size() == 1u && PresetWithLines({}, lines).headerLines[0].end.pattern == "%date%");
	lines.insert(lines.begin() + 2, { { K::Header, "" }, { K::HeaderEnd, "%genre%", true } });
	CHECK(!RightEndHasNoLine(lines, 1) && RightEndHasNoLine(lines, 3));
	lines[2].pattern = "%album%";
	CHECK(RightEndHasNoLine(lines, 1) && !RightEndHasNoLine(lines, 3));
	CHECK(PresetWithLines({}, lines).headerLines.size() == 1u && PresetWithLines({}, lines).headerLines[0].end.pattern == "%genre%");
}

// The entries of the listed lines that a line holds.
Entries Listed(const std::vector<PresetLine>& lines) {
	Entries listed;
	for (const PresetLine& line : lines) {
		if (line.kind == K::CoverText && line.lists) listed.push_back(line.pattern);
	}
	return listed;
}

// Which lines of the cover text split, as the panel reads the saved preset.
std::vector<bool> Splits(const std::vector<PresetLine>& lines) {
	std::vector<bool> splits;
	for (const CoverLine& line : ResolveCoverLines(PresetWithLines(Sample(), lines)).lines) splits.push_back(line.splits);
	return splits;
}

void ListedLinesStayWithTheirLines() {
	GroupPreset preset = Sample();
	preset.listedLines = { "[%artist%]" };
	std::vector<PresetLine> lines = LinesOfPreset(preset);
	CHECK(Listed(lines) == Entries({ "[%artist%]" }));
	CHECK(SerializePresets({ PresetWithLines(preset, lines) }) == SerializePresets({ preset }));
	CHECK(Splits(lines) == std::vector<bool>({ false, true, true }));

	// Moved down, the line still lists.
	std::swap(lines[5], lines[6]);
	CHECK(PresetWithLines(preset, lines).listedLines == Entries({ "[%artist%]" }));
	CHECK(Splits(lines) == std::vector<bool>({ true, false, true }));

	// Edited, it lists as it is written now.
	lines[6].pattern = "[%album artist%]";
	CHECK(PresetWithLines(preset, lines).listedLines == Entries({ "[%album artist%]" }));
	CHECK(Splits(lines) == std::vector<bool>({ true, false, true }));

	// Hidden, it stays listed, so it lists again once ticked.
	lines[6].shown = false;
	CHECK(PresetWithLines(preset, lines).listedLines == Entries({ "[%album artist%]" }));

	// Removed, its entry goes with it.
	lines.erase(lines.begin() + 6);
	CHECK(PresetWithLines(preset, lines).listedLines.empty());
}

void AHiddenLineKeepsItsListing() {
	GroupPreset preset = PlainGroupPreset();
	preset.coverDisplay = CoverDisplay::ImageAndText;
	preset.coverPattern = "[%artist%]|Year [%date%]";
	preset.listedLines = { "Year [%date%]" };
	preset.coverLines = { {}, { "@date", false } };
	for (int time = 0; time < 2; ++time) {
		const std::vector<PresetLine> lines = LinesOfPreset(preset);
		CHECK(Listed(lines) == Entries({ "Year [%date%]" }));
		const GroupPreset saved = PresetWithLines(preset, lines);
		CHECK(saved == preset);
		preset = saved;
	}
}

// A line with a | is a line per piece in the cover text, and each piece lists.
void ALineWithABreakListsEveryPiece() {
	std::vector<PresetLine> lines = LinesOfPreset(Sample());
	lines[5].pattern = "[%artist%]|[%composer%]";
	lines[5].lists = true;
	const GroupPreset saved = PresetWithLines(Sample(), lines);
	CHECK(saved.listedLines == Entries({ "[%artist%]", "[%composer%]" }));
	CHECK(Splits(lines) == std::vector<bool>({ false, false, true, true }));
	const std::vector<PresetLine> again = LinesOfPreset(saved);
	CHECK(Listed(again) == Entries({ "[%artist%]", "[%composer%]" }));
}

// Only an info line with something that could split has the choice; listing, it no longer splits.
void SomeLinesCannotList() {
	CHECK(CanListLine({ K::CoverText, "[%artist%]" }));
	CHECK(!CanListLine({ K::CoverText, "[%bitrate%] kbps" }));
	CHECK(!CanListLine({ K::CoverText, "%gp_tracks% - [%gp_length%]" }));
	CHECK(!CanListLine({ K::CoverText, "" }));
	CHECK(!CanListLine({ K::Header, "[%artist%]" }));
	PresetLine listing{ K::CoverText, "[%title%]" };
	CHECK(LineSplits(listing));
	listing.lists = true;
	CHECK(!LineSplits(listing));
	CHECK(LineSplits({ K::Header, "[%title%]" }));
	CHECK(!LineSplits({ K::Label, "[%title%]" }));
	CHECK(!LineSplits({ K::HeaderEnd, "[%title%]" }));
}

// A cover text whose | cut its [ ] sections reads as whole lines and joins back the same.
void BracketedBreaksBecomeWholeLines() {
	const CoverText split = SplitCoverText("[%album%|][%date%|][%genre%]");
	CHECK(split.lines == Entries({ "[%album%]", "[%date%]", "[%genre%]" }));
	CHECK(split.breaks == CoverBreaks::AfterAValue);
	CHECK(JoinCoverText(split.lines, split.breaks) == "[%album%|][%date%|][%genre%]");
	// A line added there that is not one [ ] section keeps a plain break: it shows what it shows on its own, as in the
	// editor, and opens again as written. An empty line takes no row and opens again empty.
	for (const Entries& lines : { Entries({ "[%album%]", "Year [%date%]", "[%genre%]" }), Entries({ "[%album%]", "", "[%genre%]" }),
	                              Entries({ "[a][b]", "[%album%]", "x" }), Entries({ "Year %date%", "[%album%]", "[%genre%]" }) }) {
		const std::string joined = JoinCoverText(lines, CoverBreaks::AfterAValue);
		const CoverText back = SplitCoverText(joined);
		CHECK(back.lines == lines);
		CHECK(JoinCoverText(back.lines, back.breaks) == joined);
	}
	CHECK(JoinCoverText({ "[%album%]", "Year [%date%]", "[%genre%]" }, CoverBreaks::AfterAValue) == "[%album%|]Year [%date%]|[%genre%]");
	CHECK(JoinCoverText({ "[%album%]", "", "[%genre%]" }, CoverBreaks::AfterAValue) == "[%album%|][|][%genre%]");

	const CoverText plain = SplitCoverText("[%artist%]|Year    [%date%]|");
	CHECK(plain.lines == Entries({ "[%artist%]", "Year    [%date%]", "" }));
	CHECK(plain.breaks == CoverBreaks::Plain);
	CHECK(SplitCoverText("").lines.empty());
	// What cannot be cut into whole lines that join back the same stays one line.
	for (const char* pattern : { "$if(%x%,a|b,)", "[%a% - |%b%]", "[%a%|%b%]" }) {
		const CoverText one = SplitCoverText(pattern);
		CHECK(one.lines == Entries({ pattern }));
		CHECK(JoinCoverText(one.lines, one.breaks) == pattern);
	}

	GroupPreset preset = Sample();
	preset.coverPattern = "[%album%|][%date%|][%genre%]";
	CoverBreaks breaks = CoverBreaks::Plain;
	const std::vector<PresetLine> lines = LinesOfPreset(preset, &breaks);
	CHECK(Patterns(lines, K::CoverText) == Entries({ "[%album%]", "[%date%]", "[%genre%]" }));
	CHECK(PresetWithLines(preset, lines, breaks).coverPattern == preset.coverPattern);
}

// A | typed in a cover text line breaks it, as the panel cuts the cover text: both pieces show, and the line opens again
// as two ticked lines.
void ALineWithABreakIsTwoLinesEverywhere() {
	GroupPreset preset = Sample();
	std::vector<PresetLine> lines = LinesOfPreset(preset);
	for (PresetLine& line : lines) {
		if (line.kind != K::CoverText) continue;
		if (line.pattern == "[%artist%]") line.pattern = "[%album%]|[%date%]";
		else line.shown = false;
	}
	const GroupPreset saved = PresetWithLines(preset, lines);
	CHECK(saved.coverPattern == "[%album%]|[%date%]|Year [%date%]|");
	CHECK(ResolveCoverLines(saved).lines.size() == 2u);
	CHECK(Patterns(LinesOfPreset(saved), K::CoverText) == Entries({ "[%album%]", "[%date%]", "Year [%date%] (hidden)", " (hidden)" }));

	// Joined with each break inside its line's brackets, the pieces are lines of their own as well.
	std::vector<PresetLine> bracketed = { { K::CoverText, "[%album%]|[%date%]" }, { K::CoverText, "[%genre%]" } };
	const std::string joined = PresetWithLines(preset, bracketed, CoverBreaks::AfterAValue).coverPattern;
	CHECK(joined == "[%album%|][%date%|][%genre%]");
	CHECK(SplitCoverText(joined).lines == Entries({ "[%album%]", "[%date%]", "[%genre%]" }));
}

// An emptied line takes its style away with it.
void AHeaderLineKeepsItsStyleWhereverItGoes() {
	GroupPreset preset = Sample();
	preset.headerLines[0].style = { kLargeHeaderLinePercent, true };
	std::vector<PresetLine> lines = LinesOfPreset(preset);
	CHECK(lines[0].style == (HeaderLineStyle{ kLargeHeaderLinePercent, true }) && lines[2].style.IsPlain());
	MoveItems(lines, 2, LinesMovedWith(lines, 2), 0);
	const GroupPreset moved = PresetWithLines(preset, lines);
	CHECK(HeaderPatterns(moved) == Entries({ "[%album%]", "[%album artist%]" }));
	CHECK(moved.headerLines[0].style.IsPlain() && moved.headerLines[1].style.bold);
	lines[2].pattern.clear();
	const GroupPreset emptied = PresetWithLines(preset, lines);
	CHECK(emptied.headerLines.size() == 1u && emptied.headerLines[0].style.IsPlain());
}

} // namespace

// The picture's tick and the text lines' ticks make the cover display; a display without text unticks the lines.
void TheTicksMakeTheCoverDisplay() {
	std::vector<PresetLine> lines = LinesOfPreset(Sample());
	CHECK(CoverDisplayOfTicks(true, lines) == CoverDisplay::ImageAndText);
	CHECK(CoverDisplayOfTicks(false, lines) == CoverDisplay::Text);
	for (PresetLine& line : lines) line.shown = false;
	CHECK(ShownInfoLines(lines) == 0u);
	CHECK(CoverDisplayOfTicks(true, lines) == CoverDisplay::Image);
	CHECK(CoverDisplayOfTicks(false, lines) == CoverDisplay::Nothing);

	std::vector<PresetLine> imageOnly = LinesOfPreset(Sample());
	SetTicksOfDisplay(CoverDisplay::Image, imageOnly);
	CHECK(ShownInfoLines(imageOnly) == 0u);
	CHECK(CoverDisplayOfTicks(true, imageOnly) == CoverDisplay::Image);
	std::vector<PresetLine> withText = LinesOfPreset(Sample());
	SetTicksOfDisplay(CoverDisplay::ImageAndText, withText);
	CHECK(ShownInfoLines(withText) == ShownInfoLines(LinesOfPreset(Sample())));
}

// Back from the Code view a line is edited as chips or as its pattern by what it holds now. The sort line keeps what its
// own button chose.
void ALineIsEditedAsCodeWhileNoChipCanShowIt() {
	std::vector<PresetLine> lines = LinesOfPreset(Sample());
	lines[2].pattern = "$left(%album%,3)";
	std::vector<bool> code = LinesInCode(lines);
	CHECK(!code[0] && code[2] && !code[10]);
	lines[0].pattern = "$upper(%album artist%)";
	lines[2].pattern = "[%album%]";
	code[10] = true;
	code = LinesInCode(lines, code);
	CHECK(code.size() == lines.size() && code[0] && !code[2] && code[10]);
}

void RunPresetLinesTests() {
	ALineIsEditedAsCodeWhileNoChipCanShowIt();
	AHeaderLineKeepsItsStyleWhereverItGoes();
	APresetBecomesLinesAndBack();
	NamesAndTicksStayWithTheirLines();
	HidingALineKeepsItInThePreset();
	EmptyLinesAreLeftOut();
	NewLinesGoAtTheEndOfTheirKind();
	SomeLinesStay();
	RemovingTheOpenLineOpensItsNeighbour();
	LinesMoveWithinTheirKind();
	RightEndsAreLines();
	AHeaderLineTakesItsRightEndAlong();
	ANewLineStartsWithItsRightEndOff();
	ARightEndNeedsSomethingInItsLine();
	ListedLinesStayWithTheirLines();
	AHiddenLineKeepsItsListing();
	ALineWithABreakListsEveryPiece();
	SomeLinesCannotList();
	BracketedBreaksBecomeWholeLines();
	ALineWithABreakIsTwoLinesEverywhere();
	TheTicksMakeTheCoverDisplay();
}
