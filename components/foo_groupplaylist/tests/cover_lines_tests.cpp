#include "check.h"

#include <optional>
#include <string>
#include <vector>

#include "groups/cover_line_looks.h"
#include "groups/cover_lines.h"
#include "groups/group_keys.h"
#include "groups/preset_migration.h"
#include "preset_editor/preset_lines.h"
#include "shown_cover_lines.h"
#include "test_format.h"

namespace {

using test_format::Format;
using test_format::Track;
using K = PresetLineKind;
using Entries = std::vector<std::string>;
using L = CoverLineLook;

GroupPreset WithCoverText(const std::string& coverPattern) {
	GroupPreset preset = PlainGroupPreset();
	preset.coverPattern = coverPattern;
	preset.coverDisplay = CoverDisplay::ImageAndText;
	return preset;
}

GroupPreset DefaultAlbum() {
	for (const GroupPreset& preset : DefaultGroupPresets()) {
		if (preset.name == kDefaultGroupPresetName) return preset;
	}
	return {};
}

void Hide(std::vector<PresetLine>& lines, const std::string& pattern) {
	for (PresetLine& line : lines) {
		if (line.kind == K::CoverText && line.pattern == pattern) line.shown = false;
	}
}

Entries Shown(const CoverLines& cover) {
	return ShownCoverLines(cover);
}

// What the panel shows once the editor saved these lines.
CoverLines Saved(const GroupPreset& preset, const std::vector<PresetLine>& lines, CoverBreaks breaks = CoverBreaks::Plain) {
	return ResolveCoverLines(PresetWithLines(preset, lines, breaks));
}

// The value of each line for a track, as the panel and the preview format it.
Entries Values(const CoverLines& cover, const Track& track) {
	Entries values;
	for (const CoverLine& line : cover.lines) {
		values.push_back(CoverLineText(line, [&] { return Format(line.pattern, track, false); }, [&] { return PatternLines(Format(cover.text, track, false), cover.lineBreak); }));
	}
	return values;
}

void AWrittenLineStaysAsWrittenWhenAnotherIsHidden() {
	const GroupPreset preset = WithCoverText("[%artist%]|Released [%date%]|$left(%date%,4)|[%comment%]");
	std::vector<PresetLine> lines = LinesOfPreset(preset);
	Hide(lines, "[%comment%]");
	CHECK(Shown(Saved(preset, lines)) == Entries({ "[%artist%]", "Released [%date%]", "$left(%date%,4)" }));
}

void TheDefaultBitrateLineStaysAsWritten() {
	const GroupPreset album = DefaultAlbum();
	std::vector<PresetLine> lines = LinesOfPreset(album);
	Hide(lines, "[%comment%]");
	CHECK(Shown(Saved(album, lines)) == Entries({ "[%artist%]", "{Year}: [%date%]", "{Codec}: [%codec%]", "{Bitrate}: [%bitrate%]kbps", "{Sample rate}: [%samplerate%]Hz" }));
}

// A line keeps its name through the editor, and while its pattern changes; a name written in the editor is kept as
// written.
void ALineKeepsItsNameThroughTheEditor() {
	GroupPreset album = DefaultAlbum();
	album.coverPattern = "[%artist%]|[%date%]|[%bitrate% kbps]";
	album.coverLines = { {}, { "@date" }, { "@bitrate" } };
	CHECK(Shown(ResolveCoverLines(album)) == Entries({ "[%artist%]", "{Year}: [%date%]", "{Bitrate}: [%bitrate% kbps]" }));
	std::vector<PresetLine> lines = LinesOfPreset(album);
	CHECK(PresetWithLines(album, lines) == album);
	for (PresetLine& line : lines) {
		if (line.pattern == "[%date%]") line.pattern = "Released [%date%]";
		if (line.pattern == "[%artist%]") line.name = KeptCoverLineName("By");
	}
	CHECK(Shown(Saved(album, lines)) == Entries({ "By: [%artist%]", "{Year}: Released [%date%]", "{Bitrate}: [%bitrate% kbps]" }));
}

// An item's key is its name in English, translated where it shows; any other name shows as written, one that starts
// with @ too.
void ANameIsAnItemOrAsWritten() {
	using Kind = CoverLineName::Kind;
	CHECK((ReadCoverLineName("@date", "[%date%]") == CoverLineName{ Kind::Item, "Year" }));
	CHECK((ReadCoverLineName("Year", "[%date%]") == CoverLineName{ Kind::Written, "Year" }));
	CHECK((ReadCoverLineName("", "[%date%]") == CoverLineName{}));
	CHECK(KeptCoverLineName("@date") == "@@date");
	CHECK((ReadCoverLineName(KeptCoverLineName("@date"), "") == CoverLineName{ Kind::Written, "@date" }));
	CHECK((ReadCoverLineName("@mood", "") == CoverLineName{ Kind::Written, "@mood" }));
	CHECK(ItemCoverLineName(*InfoItemOfEntry("@label")) == "@label");
	CHECK(ItemCoverLineName(*InfoItemOfEntry("@artist")).empty());
}

// A line named after its first field (kFirstFieldName) takes the field of its first field chip, and nothing while it
// has none; a field inside a function is not a chip of its own. A line kept without a name, or with a written one, is
// never named after a field.
void ALineNamedAfterItsFirstFieldFollowsIt() {
	using Kind = CoverLineName::Kind;
	CHECK(FirstFieldOf("Released [%date%] on [%label%]") == "date");
	CHECK(FirstFieldOf("$left(%date%,4)").empty());
	CHECK((ReadCoverLineName(kFirstFieldName, "") == CoverLineName{ Kind::Field, "" }));
	CHECK((ReadCoverLineName(kFirstFieldName, "[%date%]") == CoverLineName{ Kind::Field, "date" }));
	CHECK((ReadCoverLineName(kFirstFieldName, "$left(%date%,4) [%genre%]") == CoverLineName{ Kind::Field, "genre" }));
	CHECK((ReadCoverLineName(kFirstFieldName, "$left(%date%,4)") == CoverLineName{ Kind::Field, "" }));
	CHECK((ReadCoverLineName("", "[%date%]") == CoverLineName{}));
	CHECK((ReadCoverLineName(KeptCoverLineName("@"), "[%date%]") == CoverLineName{ Kind::Written, "@" }));
}

// A cover text line added in the editor is named after its first field chip until its name is changed: through every
// change of its chips it follows the first one. A name cleared stays cleared, and a name written stays as written,
// whatever chips come later.
void ANewLineIsNamedAfterItsFirstChipUntilItsNameChanges() {
	const GroupPreset preset = WithCoverText("[%artist%]");
	std::vector<PresetLine> lines = LinesOfPreset(preset);
	const size_t added = PlaceForNewLine(lines, K::CoverText);
	lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(added), NewPresetLine(K::CoverText));
	CHECK(lines[added].name == kFirstFieldName);
	lines[added].pattern = "[%codec%]";
	CHECK(Shown(Saved(preset, lines)) == Entries({ "[%artist%]", "{%codec%}: [%codec%]" }));
	lines[added].pattern = "[%genre%] [%codec%]";
	CHECK(Shown(Saved(preset, lines)) == Entries({ "[%artist%]", "{%genre%}: [%genre%] [%codec%]" }));
	std::vector<PresetLine> cleared = lines;
	cleared[added].name = KeptCoverLineName("");
	cleared[added].pattern = "[%codec%]";
	CHECK(Shown(Saved(preset, cleared)) == Entries({ "[%artist%]", "[%codec%]" }));
	std::vector<PresetLine> written = lines;
	written[added].name = KeptCoverLineName("Format");
	written[added].pattern = "[%codec%]";
	CHECK(Shown(Saved(preset, written)) == Entries({ "[%artist%]", "Format: [%codec%]" }));
	// The lines of other kinds have no name.
	CHECK(NewPresetLine(K::Label).name.empty());
}

// The four states of a name: named after a first field that the line does not have yet, named after its first field,
// cleared, and written. Each comes back the same from the saved presets and from the editor.
void TheFourStatesOfANameAreKept() {
	GroupPreset preset = WithCoverText("'-'|[%date%]|[%genre%]|[%codec%]");
	preset.name = "Named";
	preset.coverLines = { { kFirstFieldName }, { kFirstFieldName }, { "" }, { "Format" } };
	CHECK(Shown(ResolveCoverLines(preset)) == Entries({ "{}: '-'", "{%date%}: [%date%]", "[%genre%]", "Format: [%codec%]" }));
	CHECK(ParsePresets(SerializePresets({ preset })) == std::vector<GroupPreset>{ preset });
	CHECK(PresetWithLines(preset, LinesOfPreset(preset)) == preset);
}

// With breaks only after a value, an empty date does not move the genre into the date's place: each cover's lines are
// compared line by line.
void DimmingComparesTheSameLineWhenAValueIsEmpty() {
	const GroupPreset preset = WithCoverText("[%album%|][%date%|][%genre%]");
	const CoverLines cover = ResolveCoverLines(preset);
	const Track dated = { { "album", "A" }, { "date", "1999" }, { "genre", "Rock" } };
	const Track undated = { { "album", "A" }, { "genre", "Rock" } };
	const Entries first = Values(cover, dated);
	const Entries second = Values(cover, undated);
	CHECK(first == Entries({ "A", "1999", "Rock" }));
	CHECK(second == Entries({ "A", "", "Rock" }));
	const std::vector<std::vector<CoverLineLook>> looks = CoverLineLooks({ first, second });
	CHECK(looks.size() == 2);
	if (looks.size() == 2) CHECK((looks[1] == std::vector<CoverLineLook>{ L::Dimmed, L::Normal, L::Dimmed }));
	// With plain breaks the cover text is formatted once and cut, which gives the same values.
	const GroupPreset plain = WithCoverText("[%album%]|[%date%]|[%genre%]");
	CHECK(Values(ResolveCoverLines(plain), undated) == second);
}

// A | in a tag is part of its value: the lines below stay in their places, on screen and in the key.
void ABarInATagMovesNoLine() {
	const Track track = { { "artist", "A|B" }, { "date", "1999" }, { "genre", "Rock" } };
	GroupPreset preset = WithCoverText("[%artist%]|[%date%]|[%genre%]");
	CHECK(Values(ResolveCoverLines(preset), track) == Entries({ "A|B", "1999", "Rock" }));
	preset.coverLines = { {}, { "", false } };
	CHECK(Values(ResolveCoverLines(preset), track) == Entries({ "A|B", "Rock" }));
	// Only the hidden year differs, so the key is the same.
	const BlockKeyPlan plan = PlanBlockKey(preset);
	const auto key = [&](const Track& of) { return BlockKey(plan, [&](size_t pattern) { return Format(plan.patterns[pattern], of); }); };
	Track other = track;
	other["date"] = "2000";
	CHECK(key(track) == key(other));
	other["genre"] = "Pop";
	CHECK(key(track) != key(other));
}

// A line with a | that is part of it, in quotes or in a function, stays the one line the user wrote: on screen, in the
// saved presets and in the editor.
void ALineWithABarOfItsOwnStaysOneLine() {
	GroupPreset preset = WithCoverText("[%artist%]|[%date%]");
	preset.name = "Bars";
	std::vector<PresetLine> lines = LinesOfPreset(preset);
	PresetLine line = NewPresetLine(K::CoverText);
	line.pattern = "[%genre%' | '%codec%]";
	line.name = "Kind";
	line.lists = true;
	lines.insert(lines.begin() + 4, line);
	const GroupPreset saved = PresetWithLines(preset, lines);
	const Entries shown = { "[%artist%]", "Kind: [%genre%' | '%codec%]", "[%date%]" };
	CHECK(Shown(ResolveCoverLines(saved)) == shown);
	const Track track = { { "artist", "A" }, { "genre", "Rock" }, { "codec", "FLAC" }, { "date", "1999" } };
	CHECK(Values(ResolveCoverLines(saved), track) == Entries({ "A", "Rock | FLAC", "1999" }));
	CHECK(saved.listedLines == Entries({ line.pattern }));
	CHECK(ResolveCoverLines(saved).lines.size() == 3 && !ResolveCoverLines(saved).lines[1].splits && ResolveCoverLines(saved).lines[2].splits);
	const std::vector<GroupPreset> parsed = ParsePresets(SerializePresets({ saved }));
	CHECK(parsed == std::vector<GroupPreset>{ saved });
	if (parsed.size() != 1) return;
	// Opened again: the same lines, each with its name and choices, and the preview finds each one's line.
	const std::vector<PresetLine> again = LinesOfPreset(parsed[0]);
	CHECK(again.size() == lines.size());
	CHECK(again[4].pattern == line.pattern && again[4].name == "Kind" && again[4].lists && again[4].shown);
	CHECK(again[5].pattern == "[%date%]" && again[5].name.empty() && !again[5].lists);
	CHECK(PresetWithLines(parsed[0], again) == saved);
	const std::vector<size_t> sources = LinesOfCoverText(again);
	const CoverLines cover = ResolveCoverLines(parsed[0]);
	CHECK(sources == std::vector<size_t>({ 3, 4, 4, 5 }));
	CHECK(cover.lines.size() == 3 && sources[cover.lines[1].source] == 4 && sources[cover.lines[2].source] == 5);
	// Hidden, it leaves the panel and still opens as one line.
	std::vector<PresetLine> hidden = again;
	hidden[4].shown = false;
	const GroupPreset without = PresetWithLines(parsed[0], hidden);
	CHECK(Shown(ResolveCoverLines(without)) == Entries({ "[%artist%]", "[%date%]" }));
	CHECK(ParsePresets(SerializePresets({ without })) == std::vector<GroupPreset>{ without });
	CHECK(LinesOfPreset(without).size() == lines.size() && !LinesOfPreset(without)[4].shown);
	// The line taken out, the text alone says its lines again, and nothing is marked.
	hidden.erase(hidden.begin() + 4);
	CHECK(PresetWithLines(parsed[0], hidden) == preset);
}

// A line with an open quote or bracket, or a % without its partner, is still its own line: the lines around it show as
// they are written, and every line opens again with its name.
void AnUnfinishedLineLeavesTheOthersAlone() {
	for (const char* unfinished : { "Don't [%date%]", "[%date%", "$left(%date%,4", "100% [%date%]", "[%date]" }) {
		GroupPreset preset = WithCoverText("[%artist%]|[%date%]|[%genre%]");
		preset.name = "Open";
		preset.coverLines = { { "By" }, {}, { "Kind" } };
		std::vector<PresetLine> lines = LinesOfPreset(preset);
		lines[4].pattern = unfinished;
		const GroupPreset saved = PresetWithLines(preset, lines);
		CHECK(Shown(ResolveCoverLines(saved)) == Entries({ "By: [%artist%]", unfinished, "Kind: [%genre%]" }));
		const Entries values = Values(ResolveCoverLines(saved), { { "artist", "A" }, { "date", "1999" }, { "genre", "Rock" } });
		CHECK(values.size() == 3 && values[0] == "A" && values[2] == "Rock");
		const std::vector<GroupPreset> parsed = ParsePresets(SerializePresets({ saved }));
		CHECK(parsed == std::vector<GroupPreset>{ saved });
		CHECK(parsed.size() == 1 && PresetWithLines(parsed[0], LinesOfPreset(parsed[0])) == saved);
		CHECK(LinesOfPreset(saved)[5].name == "Kind");
		// Every shown line counts in the key, as the cover text formatted as a whole would not have it here.
		CHECK(PlanBlockKey(saved).parts.size() == 4);
		// Each is formatted on its own, not as a piece of one text.
		for (const CoverLine& line : ResolveCoverLines(saved).lines) CHECK(!line.piece);
	}
}

// A preset saved without marks whose | cannot be cut opens as one line and keeps, through an OK, what it holds of each
// piece, though the line has no room for it.
void AnUncutTextKeepsItsPiecesUntilItIsEdited() {
	GroupPreset preset = WithCoverText("[%artist%]|'by|on' [%date%]");
	preset.coverLines = { { "By" }, { "", false }, { "On" } };
	preset.listedLines = { "on' [%date%]" };
	const Entries shown = Shown(ResolveCoverLines(preset));
	CHECK(shown.size() == 2);
	std::vector<PresetLine> lines = LinesOfPreset(preset);
	CHECK(CountOfKind(lines, K::CoverText) == 1);
	CHECK(lines[3].pattern == preset.coverPattern && lines[3].name == "By" && lines[3].shown && lines[3].lists);
	CHECK(PresetWithLines(preset, lines) == preset);
	// Unticked with the text off, the pieces wait as they were.
	lines[3].shown = false;
	CHECK(PresetWithLines(preset, lines) == preset);
	// Its text edited, it is the line the user wrote.
	lines[3].shown = true;
	lines[3].pattern += " x";
	const GroupPreset edited = PresetWithLines(preset, lines);
	CHECK(edited.coverLinesMarked);
	CHECK(Shown(ResolveCoverLines(edited)) == Entries({ "By: " + preset.coverPattern + " x" }));
	CHECK(edited.listedLines == Entries({ preset.coverPattern + " x" }));
}

// While the text of such a line stays, it shows as the rows it had, whatever else changes: its name, its listing, or the
// lines around it.
void AnUncutTextKeepsItsRowsWhileItsTextStays() {
	const Track track = { { "album", "A" }, { "date", "1999" }, { "genre", "Rock" }, { "codec", "FLAC" } };
	for (const char* text : { "%album%[|%date%][|%genre%]", "[%album%|%date%]", "[%album%]|'by|on' [%date%]" }) {
		GroupPreset preset = WithCoverText(text);
		preset.name = "Old";
		preset.coverLines = { {}, { "Second" } };
		const Entries rows = Values(ResolveCoverLines(preset), track);
		CHECK(rows.size() > 1);
		const std::vector<PresetLine> lines = LinesOfPreset(preset);
		CHECK(CountOfKind(lines, K::CoverText) == 1);

		std::vector<PresetLine> changed = lines;
		changed[3].name = "First";
		const GroupPreset renamed = PresetWithLines(preset, changed);
		CHECK(renamed.coverPattern == preset.coverPattern && !renamed.coverLinesMarked);
		CHECK(Values(ResolveCoverLines(renamed), track) == rows);
		CHECK((renamed.coverLines == std::vector<CoverLineInfo>{ { "First" }, { "Second" } }));

		changed = lines;
		changed[3].lists = true;
		const GroupPreset listing = PresetWithLines(preset, changed);
		CHECK(Values(ResolveCoverLines(listing), track) == rows);
		CHECK(listing.listedLines == PatternLines(text));
		CHECK(listing.coverLines == preset.coverLines);

		// A line added after it, then moved before it.
		PresetLine added = NewPresetLine(K::CoverText);
		added.pattern = "[%codec%]";
		changed = lines;
		changed.insert(changed.begin() + 4, added);
		const GroupPreset longer = PresetWithLines(preset, changed);
		Entries after = rows;
		after.push_back("FLAC");
		CHECK(Values(ResolveCoverLines(longer), track) == after);
		CHECK(ParsePresets(SerializePresets({ longer })) == std::vector<GroupPreset>{ longer });
		CHECK(PresetWithLines(longer, LinesOfPreset(longer)) == longer);
		// The added line has the name of its own field.
		CHECK(ResolveCoverLines(longer).lines.back().name.text == "codec");
		CHECK(ResolveCoverLines(longer).lines[1].name.text == "Second");

		std::swap(changed[3], changed[4]);
		Entries moved = rows;
		moved.insert(moved.begin(), "FLAC");
		const CoverLines first = Saved(preset, changed);
		CHECK(Values(first, track) == moved);
		CHECK(first.lines[2].name.text == "Second");
	}
}

// A row hidden or listing beside others of the line stays so while the user leaves the line's own tick and listing.
void TheRowsOfAnUncutTextKeepTheirTicks() {
	GroupPreset preset = WithCoverText("%album%[|%date%][|%genre%]");
	preset.coverLines = { {}, { "", false } };
	preset.listedLines = { "%genre%]" };
	std::vector<PresetLine> lines = LinesOfPreset(preset);
	PresetLine added = NewPresetLine(K::CoverText);
	added.pattern = "[%codec%]";
	lines.insert(lines.begin() + 4, added);
	lines[3].name = "First";
	const GroupPreset saved = PresetWithLines(preset, lines);
	CHECK((saved.coverLines == std::vector<CoverLineInfo>{ { "First" }, { "", false }, {}, { kFirstFieldName } }));
	CHECK(saved.listedLines == preset.listedLines);
	// Unticked beside a shown line, all its rows hide; no longer listing, none lists.
	lines[3].shown = false;
	lines[3].lists = false;
	const GroupPreset hidden = PresetWithLines(preset, lines);
	CHECK((hidden.coverLines == std::vector<CoverLineInfo>{ { "First", false }, { "", false }, { "", false }, { kFirstFieldName } }));
	CHECK(hidden.listedLines.empty());
	// Its text edited, the lines around it are lines of their own again.
	lines[3] = LinesOfPreset(preset)[3];
	lines[3].pattern = "%album%[ '|' %date%]";
	CHECK(CountOfKind(LinesOfPreset(PresetWithLines(preset, lines)), K::CoverText) == 2);
}

// A cover keeps a row per line. An empty value gives up its row whichever lines are hidden, so ticking one line never
// moves another. Only a line written empty keeps its row.
void EachLineIsARowAndAnEmptyValueFollowsOneRule() {
	const auto takesRows = [](const CoverLines& cover) {
		std::vector<bool> rows;
		for (const CoverLine& line : cover.lines) rows.push_back(line.takesRow);
		return rows;
	};
	const CoverLines plain = ResolveCoverLines(WithCoverText("[%artist%]|Year [%date%]|"));
	CHECK(takesRows(plain) == std::vector<bool>({ false, false, true }));
	CHECK(plain.wholeText);
	const CoverLines bracketed = ResolveCoverLines(WithCoverText("[%album%|]Year [%date%]|[%genre%]"));
	CHECK(takesRows(bracketed) == std::vector<bool>({ false, false, false }));
	GroupPreset hidden = WithCoverText("[%artist%]|Year [%date%]|");
	hidden.coverLines = { { "", false } };
	const CoverLines someHidden = ResolveCoverLines(hidden);
	CHECK(takesRows(someHidden) == std::vector<bool>({ false, true }));
	CHECK(!someHidden.wholeText);
	CHECK(someHidden.lines.size() == 2 && someHidden.lines[0].source == 1 && someHidden.lines[0].piece == std::optional<size_t>(1));
	// A text that cannot be cut into lines that stand alone is a row per piece, each a piece of the formatted text.
	const CoverLines quoted = ResolveCoverLines(WithCoverText("[%artist%]|'by|on' [%date%]"));
	CHECK(quoted.lines.size() == 3);
	if (quoted.lines.size() == 3) CHECK(quoted.lines[2].piece == std::optional<size_t>(2));
	CHECK(ResolveCoverLines(WithCoverText("")).lines.empty());
	GroupPreset image = WithCoverText("[%album%]");
	image.coverDisplay = CoverDisplay::Image;
	CHECK(ResolveCoverLines(image).lines.empty());
}

// A line of several fields in a cover text that breaks only after a value keeps its line when another is hidden. A
// picked line saved as a piece of the cover text ("][%artist% %date%", the 0.12 form) shows it too.
void AManyFieldLineOfABracketedCoverTextIsFoundEverywhere() {
	const GroupPreset preset = WithCoverText("[%album%|][%artist% %date%|][%genre%]");
	CoverBreaks breaks = CoverBreaks::Plain;
	std::vector<PresetLine> lines = LinesOfPreset(preset, &breaks);
	Hide(lines, "[%genre%]");
	CHECK(PresetWithLines(preset, lines, breaks).coverPattern == preset.coverPattern);
	CHECK(Shown(Saved(preset, lines, breaks)) == Entries({ "[%album%]", "[%artist% %date%]" }));

	const GroupPreset folded = FoldPickedLines(preset, Entries({ "@album", "][%artist% %date%" }));
	CHECK(Shown(ResolveCoverLines(folded)) == Entries({ "[%album%]", "[%artist% %date%]" }));
	std::vector<std::string> shown;
	for (const PresetLine& line : LinesOfPreset(folded)) {
		if (line.kind == K::CoverText && line.shown) shown.push_back(line.pattern);
	}
	CHECK(shown == Entries({ "[%album%]", "[%artist% %date%]" }));
}

// The editor maps each line of the cover text it saves back to its own line, a line with a | to each piece.
void EachLineOfTheSavedCoverTextHasItsEditorLine() {
	std::vector<PresetLine> lines = LinesOfPreset(WithCoverText("[%artist%]|[%date%]"));
	lines[3].pattern = "[%album%]|[%artist%]";
	CHECK(LinesOfCoverText(lines) == std::vector<size_t>({ 3, 3, 4 }));
	// Its name goes on the first piece, and both pieces show or hide with it.
	lines[3].name = "Names";
	lines[3].shown = false;
	const GroupPreset saved = PresetWithLines(WithCoverText(""), lines);
	CHECK(saved.coverPattern == "[%album%]|[%artist%]|[%date%]");
	CHECK((saved.coverLines == std::vector<CoverLineInfo>{ { "Names", false }, { "", false } }));
}

// With every line shown the covers split on the cover text formatted as a whole. With a line hidden, the shown lines of a
// plain cover text are pieces of it.
void TheKeyFormatsTheCoverTextOnce() {
	GroupPreset preset = WithCoverText("[%artist%]|Released [%date%]|[%genre%]");
	const std::string text = ResolveCoverLines(preset).text;
	const BlockKeyPlan whole = PlanBlockKey(preset);
	CHECK(whole.patterns == Entries({ preset.coverKeyPattern, text }));
	CHECK(whole.parts.size() == 2);
	preset.coverLines = { { "", false } };
	const BlockKeyPlan some = PlanBlockKey(preset);
	CHECK(some.patterns == Entries({ preset.coverKeyPattern, text }));
	CHECK(some.parts.size() == 3);
}

} // namespace

void RunCoverLinesTests() {
	AWrittenLineStaysAsWrittenWhenAnotherIsHidden();
	TheDefaultBitrateLineStaysAsWritten();
	ALineKeepsItsNameThroughTheEditor();
	ANameIsAnItemOrAsWritten();
	ALineNamedAfterItsFirstFieldFollowsIt();
	ANewLineIsNamedAfterItsFirstChipUntilItsNameChanges();
	TheFourStatesOfANameAreKept();
	DimmingComparesTheSameLineWhenAValueIsEmpty();
	EachLineIsARowAndAnEmptyValueFollowsOneRule();
	AManyFieldLineOfABracketedCoverTextIsFoundEverywhere();
	EachLineOfTheSavedCoverTextHasItsEditorLine();
	TheKeyFormatsTheCoverTextOnce();
	ABarInATagMovesNoLine();
	ALineWithABarOfItsOwnStaysOneLine();
	AnUnfinishedLineLeavesTheOthersAlone();
	AnUncutTextKeepsItsPiecesUntilItIsEdited();
	AnUncutTextKeepsItsRowsWhileItsTextStays();
	TheRowsOfAnUncutTextKeepTheirTicks();
}
