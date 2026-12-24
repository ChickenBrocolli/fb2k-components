#include "check.h"

#include <optional>
#include <string>
#include <vector>

#include "groups/cover_lines.h"
#include "groups/group_keys.h"
#include "groups/group_model.h"
#include "groups/group_values.h"
#include "groups/preset_draft.h"
#include "groups/preset_migration.h"
#include "language/ui_text.h"
#include "preset_editor/preset_lines.h"
#include "test_format.h"

namespace {

using test_format::Format;
using test_format::Track;
using Texts = std::vector<std::string>;

std::string EnglishTrackCount(size_t tracks) {
	return TrackCountText(tracks, false);
}

std::string KoreanTrackCount(size_t tracks) {
	return TrackCountText(tracks, true);
}

// A track with the group fields of values, as the panel's hook gives them: a field without a value is missing.
Track WithGroupFields(Track track, const GroupValues& values, std::string (*trackCount)(size_t) = &EnglishTrackCount) {
	const std::pair<const char*, GroupField> fields[] = { { "gp_tracks", GroupField::Tracks }, { "gp_track_count", GroupField::TrackCount },
		{ "gp_length", GroupField::Length }, { "gp_bitrate", GroupField::Bitrate }, { "gp_size", GroupField::Size }, { "gp_playcount", GroupField::Playcount } };
	for (const auto& [name, field] : fields) {
		const std::string text = GroupFieldText(field, values, trackCount);
		if (!text.empty()) track[name] = text;
	}
	return track;
}

GroupPreset WithCoverText(const std::string& coverPattern, Texts listed = {}) {
	GroupPreset preset = PlainGroupPreset();
	preset.coverPattern = coverPattern;
	preset.coverDisplay = CoverDisplay::ImageAndText;
	preset.listedLines = std::move(listed);
	return preset;
}

// The value of each cover line for the tracks, as the panel makes it.
Texts CoverValues(const GroupPreset& preset, const std::vector<Track>& tracks) {
	const GroupValueSums sums(std::vector<TrackFacts>(tracks.size(), TrackFacts{ 60 }));
	const GroupValues values = sums.Of(0, tracks.size());
	Texts shown;
	const CoverLines cover = ResolveCoverLines(preset);
	for (const CoverLine& line : cover.lines) {
		const LineValuePlan plan = PlanLineValue(line);
		const auto formatLine = [&](size_t item) {
			const Track track = WithGroupFields(tracks[item], values);
			return CoverLineText(line, [&] { return Format(line.pattern, track, false); }, [&] { return PatternLines(Format(cover.text, track, false), cover.lineBreak); });
		};
		const auto formatPiece = [&](size_t piece, size_t item) { return Format(plan.pieces[piece].pattern, WithGroupFields(tracks[item], values), false); };
		shown.push_back(LineValueOf(plan, 0, tracks.size(), formatPiece, formatLine));
	}
	return shown;
}

void TextValuesListThreeAndCountTheRest() {
	CHECK(ListedValues({ "A" }, false) == "A");
	CHECK(ListedValues({ "A", "B", "A" }, false) == "A, B");
	CHECK(ListedValues({ "C", "A", "B" }, false) == "C, A, B");
	CHECK(ListedValues({ "A", "B", "C", "D", "E", "B" }, false) == "A, B, C +2");
	CHECK(ListedValues({ "", "A", "" }, false) == "A");
	// Whole numbers are the same however many zeros lead them; the first met shows.
	CHECK(ListedValues({ "1", "01", "2" }, false) == "1, 2");
	CHECK(ListedValues({ "01", "1" }, false) == "01");
	CHECK(ListedValues({ "2", "02", "1", "001" }, true) == "1\xE2\x80\x93" "2");
	CHECK(ListedValues({ "", "" }, false).empty());
	CHECK(ListedValues({}, false).empty());
}

// However many values there are, each shows once, where it was first met.
void ManyValuesKeepTheOrderTheyWereMetIn() {
	std::vector<std::string> values;
	std::string all;
	for (int round = 0; round < 2; ++round) {
		for (int number = 0; number < 3000; ++number) {
			values.push_back("Artist " + std::to_string((number * 7) % 3000));
			if (round == 0) all += (all.empty() ? "" : ", ") + values.back();
		}
	}
	CHECK(ListedValues(values, false) == "Artist 0, Artist 7, Artist 14 +2997");
	CHECK(ListedValues(values, false, true) == all);
}

// A cut line under the pointer shows every text value. Numbers keep their range: it holds them all already.
void EveryTextValueShowsWhenAsked() {
	CHECK(ListedValues({ "A", "B", "C", "D", "E", "B" }, false, true) == "A, B, C, D, E");
	CHECK(ListedValues({ "A", "B" }, false, true) == "A, B");
	CHECK(ListedValues({ "2009", "2001", "2004", "2002" }, false, true) == "2001\xE2\x80\x93" "2009");
	CoverLine line;
	line.pattern = "%artist%";
	line.splits = false;
	const LineValuePlan plan = PlanLineValue(line);
	const Texts artists = { "A", "B", "C", "D", "E" };
	const auto formatPiece = [&](size_t, size_t item) { return artists[item]; };
	const auto formatLine = [&](size_t item) { return artists[item]; };
	CHECK(LineValueOf(plan, 0, artists.size(), formatPiece, formatLine) == "A, B, C +2");
	CHECK(LineValueOf(plan, 0, artists.size(), formatPiece, formatLine, true) == "A, B, C, D, E");
}

void WholeNumbersListInOrderAndRunAsARange() {
	CHECK(ListedValues({ "2003", "2001", "2002" }, false) == "2001, 2002, 2003");
	CHECK(ListedValues({ "2009", "2001", "2004", "2002" }, false) == "2001\xE2\x80\x93" "2009");
	CHECK(ListedValues({ "10", "9" }, false) == "9, 10");
	CHECK(ListedValues({ "07", "10" }, false) == "07, 10");
	// A value that is not only digits lists them all as text.
	CHECK(ListedValues({ "2001", "2002-05", "1999" }, false) == "2001, 2002-05, 1999");
}

void ABitrateRunsAsARangeFromTwoValues() {
	CHECK(ListedValues({ "320" }, true) == "320");
	CHECK(ListedValues({ "320", "128", "320" }, true) == "128\xE2\x80\x93" "320");
	CHECK(ListedValues({ "", "" }, true).empty());
}

// As pfc::format_time and pfc::format_file_size_short write them.
void LengthsAndSizesReadAsFoobar2000WritesThem() {
	CHECK(LengthText(0) == "0:00");
	CHECK(LengthText(59) == "0:59");
	CHECK(LengthText(2911) == "48:31");
	CHECK(LengthText(3723) == "1:02:03");
	CHECK(LengthText(90061) == "1d 1:01:01");
	CHECK(LengthText(604800) == "1wk 0d 0:00:00");
	CHECK(LengthText(694861) == "1wk 1d 1:01:01");
	CHECK(SizeText(0) == "0 B");
	CHECK(SizeText(1023) == "1023 B");
	CHECK(SizeText(1024) == "1 KB");
	CHECK(SizeText(1076) == "1.05 KB");
	CHECK(SizeText(1536) == "1.5 KB");
	CHECK(SizeText(43253760) == "41.2 MB");
	CHECK(SizeText(432013312) == "412 MB");
	CHECK(SizeText(1610612736) == "1.5 GB");
}

void TheSumsGiveTheValuesOfAnyRunOfTracks() {
	TrackFacts a{ 100, 320, 1000, 2 };
	TrackFacts b{ 300, 128, 3000, std::nullopt };
	TrackFacts c{ 0, 999, std::nullopt, std::nullopt };
	const GroupValueSums sums({ a, b, c });
	const GroupValues ab = sums.Of(0, 2);
	CHECK(ab.tracks == 2 && ab.seconds == 400);
	// Each bitrate counts for its track's length.
	CHECK(ab.bitrate == 176u);
	CHECK(ab.size == 4000u && ab.playcount == 2u);
	// No track with a bitrate knows its length: the plain average.
	CHECK(sums.Of(2, 3).bitrate == 999u);
	// A track without a length leaves the average of the others alone.
	CHECK(sums.Of(0, 3).bitrate == 176u);
	const GroupValues c3 = sums.Of(2, 3);
	CHECK(!c3.size && !c3.playcount && c3.seconds == 0);
	CHECK(sums.Of(1, 1).tracks == 0);
	CHECK(GroupValueSums().Of(0, 4).tracks == 4);
}

void GroupFieldsGiveTheirTexts() {
	GroupValues values;
	values.tracks = 12;
	values.seconds = 2910.6;
	values.bitrate = 245;
	values.size = 432013312;
	CHECK(GroupFieldText(GroupField::Tracks, values, &EnglishTrackCount) == "12 tracks");
	CHECK(GroupFieldText(GroupField::Tracks, values, &KoreanTrackCount) == "12\xEA\xB3\xA1");
	CHECK(GroupFieldText(GroupField::TrackCount, values, &EnglishTrackCount) == "12");
	CHECK(GroupFieldText(GroupField::Length, values, &EnglishTrackCount) == "48:31");
	CHECK(GroupFieldText(GroupField::Bitrate, values, &EnglishTrackCount) == "245");
	CHECK(GroupFieldText(GroupField::Size, values, &EnglishTrackCount) == "412 MB");
	CHECK(GroupFieldText(GroupField::Playcount, values, &EnglishTrackCount).empty());
	values.seconds = 0;
	CHECK(GroupFieldText(GroupField::Length, values, &EnglishTrackCount).empty());
}

// "12 tracks · 48:31", without the length when no track knows it, in either language.
void TheDefaultRightEndShowsWhatTheSummaryShowed() {
	for (std::string (*trackCount)(size_t) : { &EnglishTrackCount, &KoreanTrackCount }) {
		for (const double seconds : { 0.0, 59.4, 2910.6, 90061.0 }) {
			for (const size_t tracks : { size_t(1), size_t(12) }) {
				GroupValues values;
				values.tracks = tracks;
				values.seconds = seconds;
				std::string old = trackCount(tracks);
				if (seconds > 0) old += " \xC2\xB7 " + LengthText(static_cast<uint64_t>(seconds + 0.5));
				CHECK(Format(kDefaultRightEndPattern, WithGroupFields({}, values, trackCount), false) == old);
			}
		}
	}
}

void TheFieldsOfAPatternAreFoundWhateverTheirCase() {
	CHECK(GroupFieldsIn("%GP_Size% '%gp_tracks%' %album%") == FieldBit(GroupField::Size));
	CHECK(GroupFieldsIn("%gp_tracks%[ %gp_length%]") == (FieldBit(GroupField::Tracks) | FieldBit(GroupField::Length)));
	CHECK(GroupFieldsIn("%gp_liked% %gp_play_count%") == 0);
	CHECK(!UsesTrackField("%gp_size% '%album%'"));
	CHECK(UsesTrackField("%gp_size% %album%"));
	CHECK(UsesLeftOutField("[%BITRATE% kbps]"));
	CHECK(!UsesLeftOutField("'%bitrate%'"));
}

void TheDefaultPresetsUseNoGroupField() {
	for (const GroupPreset& preset : DefaultGroupPresets()) {
		for (const HeaderLine& header : preset.headerLines) CHECK(GroupFieldsIn(header.pattern) == 0 && header.end == RightEnd{});
		for (const LabelLine& label : preset.labelLines) CHECK(GroupFieldsIn(label.pattern) == 0 && label.end == RightEnd{});
		CHECK(GroupFieldsIn(preset.coverPattern) == 0 && GroupFieldsIn(preset.coverKeyPattern) == 0);
		CHECK(preset.listedLines.empty());
		for (const CoverLine& line : ResolveCoverLines(preset).lines) CHECK(line.splits);
	}
}

void ALineWithNothingThatSplitsHasNothingToChoose() {
	CHECK(HasNothingToSplit("[%bitrate% kbps]"));
	CHECK(HasNothingToSplit("%gp_tracks%"));
	CHECK(HasNothingToSplit("'Total: '%gp_size%"));
	CHECK(HasNothingToSplit("plain text"));
	CHECK(!HasNothingToSplit("[%artist%]"));
	CHECK(!HasNothingToSplit("[%bitrate%] %codec%"));
	CHECK(!HasNothingToSplit("$left(%date%,4)"));
}

// A listed line neither splits a cover nor counts in its key; the other lines still do.
void AListedLineLeavesTheCoverKey() {
	const GroupPreset preset = WithCoverText("[%artist%]|[%date%]", { "[%artist%]" });
	const CoverLines cover = ResolveCoverLines(preset);
	CHECK(cover.lines.size() == 2);
	if (cover.lines.size() != 2) return;
	CHECK(!cover.lines[0].splits && cover.lines[1].splits);
	const BlockKeyPlan plan = PlanBlockKey(preset, cover);
	CHECK(plan.parts.size() == 2);
	if (plan.parts.size() == 2) CHECK(plan.parts[1].line == std::optional<size_t>(1));
	// Lines picked in the info popup list by their entry as well, once folded into the preset.
	const CoverLines picked = ResolveCoverLines(FoldPickedLines(preset, std::vector<std::string>{ "[%date%]", "[%artist%]" }));
	CHECK(picked.lines.size() == 2);
	if (picked.lines.size() == 2) CHECK(picked.lines[0].splits && !picked.lines[1].splits);
	// Every line listed: the cover key alone.
	CHECK(PlanBlockKey(WithCoverText("[%artist%]|[%date%]", { "[%artist%]", "[%date%]" })).parts.size() == 1);
}

void AListedLineShowsTheValuesOfItsCover() {
	const std::vector<Track> compilation = { { { "artist", "A" }, { "date", "2001" } }, { { "artist", "B" }, { "date", "2003" } },
		{ { "artist", "A" }, { "date", "2002" } }, { { "artist", "C" } }, { { "artist", "D" }, { "date", "2009" } } };
	CHECK(CoverValues(WithCoverText("[%artist%]|[%date%]", { "[%artist%]", "[%date%]" }), compilation)
		== Texts({ "A, B, C +1", "2001\xE2\x80\x93" "2009" }));
	CHECK(CoverValues(WithCoverText("[%artist%]|[%date%]", { "[%artist%]" }), compilation) == Texts({ "A, B, C +1", "2001" }));
	CHECK(CoverValues(WithCoverText("[Released %date%]", { "[Released %date%]" }), { compilation[0], compilation[1] }) == Texts({ "Released 2001, 2003" }));
	CHECK(CoverValues(WithCoverText("[Released %date%]", { "[Released %date%]" }), { compilation[3] }) == Texts({ "" }));
}

void ABitrateShowsItsRangeWhereverItIs() {
	const std::vector<Track> mixed = { { { "bitrate", "320" } }, { { "bitrate", "128" } }, { { "bitrate", "320" } } };
	CHECK(CoverValues(WithCoverText("[%bitrate% kbps]"), mixed) == Texts({ "128\xE2\x80\x93" "320 kbps" }));
	CHECK(CoverValues(WithCoverText("[%bitrate% kbps]"), { mixed[0], mixed[2] }) == Texts({ "320 kbps" }));
	CHECK(CoverValues(WithCoverText("[%bitrate% kbps]"), { Track() }) == Texts({ "" }));
	// The bitrate does not split even beside fields that do; the others show the first track's value.
	const std::vector<Track> tagged = { { { "codec", "MP3" }, { "bitrate", "320" } }, { { "codec", "MP3" }, { "bitrate", "192" } } };
	CHECK(CoverValues(WithCoverText("%codec% [%bitrate% kbps]"), tagged) == Texts({ "MP3 192\xE2\x80\x93" "320 kbps" }));
}

void TheGroupFieldsOfACoverLineShowOnce() {
	const std::vector<Track> tracks = { { { "artist", "A" } }, { { "artist", "B" } } };
	CHECK(CoverValues(WithCoverText("%gp_tracks%|[%artist%]"), tracks) == Texts({ "2 tracks", "A" }));
	CHECK(CoverValues(WithCoverText("[%artist%] %gp_track_count%", { "[%artist%] %gp_track_count%" }), tracks) == Texts({ "A, B 2" }));
}

void APlanListsOnlyWhatChangesFromTrackToTrack() {
	CoverLine line;
	line.pattern = "$left(%date%,4)";
	line.splits = false;
	LineValuePlan plan = PlanLineValue(line);
	CHECK(plan.pieces.size() == 1 && plan.pieces[0].listed);
	line.pattern = "%gp_tracks%";
	plan = PlanLineValue(line);
	CHECK(plan.pieces.size() == 1 && !plan.pieces[0].listed);
	line.pattern = "$if(%bitrate%,hq)";
	line.splits = true;
	plan = PlanLineValue(line);
	CHECK(plan.pieces.size() == 1 && plan.pieces[0].listed);
	line.pattern = "[%artist%]";
	CHECK(PlanLineValue(line).pieces.empty() && !PlanLineValue(line).listsWhole);
	// A piece that cannot stand alone lists its whole values.
	line.pattern.clear();
	line.splits = false;
	plan = PlanLineValue(line);
	CHECK(plan.listsWhole);
	const Texts whole = { "x", "y", "x" };
	CHECK(LineValueOf(plan, 0, 3, [](size_t, size_t) { return std::string(); }, [&](size_t item) { return whole[item]; }) == "x, y");
}

// Two albums; the first has two discs.
struct Grouped {
	std::vector<Track> tracks = { { { "album", "A" }, { "disc", "1" } }, { { "album", "A" }, { "disc", "2" } }, { { "album", "B" }, { "disc", "1" } } };
	GroupValueSums sums{ std::vector<TrackFacts>{ { 60 }, { 120 }, { 30 } } };
	GroupModel model;

	// Grouped as the panel groups: every field of the whole group gives the placeholder.
	explicit Grouped(const GroupPreset& preset) {
		GroupModel::Keys albums;
		GroupModel::Keys discs;
		for (Track track : tracks) {
			for (const char* name : { "gp_tracks", "gp_track_count", "gp_length", "gp_bitrate", "gp_size", "gp_playcount" }) track[name] = kGroupValuePlaceholder;
			Texts lines;
			for (const HeaderLine& header : preset.headerLines) lines.push_back(Format(header.pattern, track, false));
			albums.push_back(JoinKeyParts(lines));
			discs.push_back(Format(preset.labelLines[0].pattern, track, false));
		}
		model.Rebuild(albums, albums, { discs });
	}

	void Show(const GroupPreset& preset) {
		const GroupTextPlan plan = PlanGroupTexts(preset);
		ShowGroupTexts(model, plan, sums, [&](size_t pattern, size_t item, const GroupValues& values) {
			return Format(plan.patterns[pattern], WithGroupFields(tracks[item], values), false);
		});
	}

	Texts Labels(size_t item) const {
		Texts shown;
		for (const GroupModel::LabelLine& line : model.LabelLinesOf(item)) shown.push_back(line.text + " | " + line.end);
		return shown;
	}
};

GroupPreset AlbumAndDisc(const std::string& header = "[%album%]", const std::string& label = "[Disc %disc%]") {
	GroupPreset preset = PlainGroupPreset();
	preset.headerLines = { { header } };
	preset.labelLines = { { label } };
	return preset;
}

void TheRightEndsShowTheValuesOfTheirGroup() {
	const GroupPreset preset = AlbumAndDisc();
	Grouped grouped(preset);
	grouped.Show(preset);
	CHECK(grouped.model.AlbumAt(0).key == "A" && grouped.model.AlbumAt(0).EndOfLine(0) == "2 tracks \xC2\xB7 3:00");
	CHECK(grouped.model.AlbumAt(1).key == "B" && grouped.model.AlbumAt(1).EndOfLine(0) == "1 track \xC2\xB7 0:30");
	CHECK(grouped.Labels(0) == Texts({ "Disc 1 | 1 track \xC2\xB7 1:00" }));
	CHECK(grouped.Labels(1) == Texts({ "Disc 2 | 1 track \xC2\xB7 2:00" }));
	// A label line whose right end is turned off, and a header end that is.
	GroupPreset quiet = preset;
	quiet.headerLines[0].end.shown = false;
	quiet.labelLines[0].end.shown = false;
	grouped.Show(quiet);
	CHECK(grouped.model.AlbumAt(0).EndOfLine(0).empty());
	CHECK(grouped.Labels(0) == Texts({ "Disc 1 | " }));
	// A right end of other fields, formatted for the first track of its group.
	GroupPreset sized = preset;
	sized.headerLines[0].end.pattern = "%album% %gp_track_count%";
	grouped.Show(sized);
	CHECK(grouped.model.AlbumAt(0).EndOfLine(0) == "A 2");
}

// Each header line shows its own right end: another text, none when it is off, none when it is empty.
void EachHeaderLineShowsItsOwnRightEnd() {
	GroupPreset preset = AlbumAndDisc();
	preset.headerLines = { { "[%album%]", {}, { "%gp_length%", true } }, { "[%album%] %gp_track_count%", {}, { "%gp_tracks%", true } },
		{ "x", {}, { "%gp_tracks%", false } }, { "y", {}, { "", true } } };
	Grouped grouped(preset);
	grouped.Show(preset);
	CHECK((SplitKeyParts(grouped.model.AlbumAt(0).key) == Texts{ "A", "A 2", "x", "y" }));
	CHECK((grouped.model.AlbumAt(0).ends == Texts{ "3:00", "2 tracks", "", "" }));
	CHECK((grouped.model.AlbumAt(1).ends == Texts{ "0:30", "1 track", "", "" }));
	// Only the second line's: the first has none.
	preset.headerLines[0].end.shown = false;
	grouped.Show(preset);
	CHECK((grouped.model.AlbumAt(0).ends == Texts{ "", "2 tracks", "", "" }));
}

void AHeaderOrLabelWithAGroupFieldShowsItsValue() {
	const GroupPreset preset = AlbumAndDisc("[%album%] %gp_track_count%", "[Disc %disc%] %gp_length%");
	Grouped grouped(preset);
	CHECK(grouped.model.AlbumCount() == 2);
	grouped.Show(preset);
	CHECK(grouped.model.AlbumAt(0).key == "A 2" && grouped.model.AlbumAt(1).key == "B 1");
	CHECK(grouped.Labels(1) == Texts({ "Disc 2 2:00 | 1 track \xC2\xB7 2:00" }));
}

void ASectionRunsFromItsLabelToTheNext() {
	GroupModel model;
	model.Rebuild({ "A", "A", "A", "A", "B" }, { "A", "A", "A", "A", "B" }, { { "1", "1", "2", "2", "1" }, { "x", "y", "x", "y", "x" } });
	CHECK(model.SectionItems(1, 0) == std::make_pair(size_t(0), size_t(2)));
	CHECK(model.SectionItems(2, 0) == std::make_pair(size_t(2), size_t(4)));
	CHECK(model.SectionItems(1, 1) == std::make_pair(size_t(1), size_t(2)));
	CHECK(model.SectionItems(4, 0) == std::make_pair(size_t(4), size_t(5)));
}

// The editor and the Groups page hand the whole preset on.
void ARenameOrACopyKeepsTheRightEndsAndListedLines() {
	GroupPreset preset = WithCoverText("[%artist%]|[%date%]", { "[%artist%]" });
	preset.name = "Mine";
	preset.headerLines[0].end = { "%gp_size%", false };
	preset.labelLines = { { "[Disc %disc%]", { "%gp_size%", false } } };
	GroupPreset renamed = PresetWithLines(preset, LinesOfPreset(preset));
	renamed.name = "Renamed";
	const SavedEdit saved = SaveEdit({ preset }, "Mine", renamed, "");
	CHECK(saved.presets.size() == 1);
	if (saved.presets.size() != 1) return;
	const GroupPreset& kept = saved.presets[0];
	CHECK(kept.name == "Renamed" && kept.headerLines == preset.headerLines);
	CHECK(kept.labelLines == preset.labelLines && kept.listedLines == Texts({ "[%artist%]" }));
	PresetDraft draft = DraftOf({ PlainGroupPreset() }, 0);
	TakeDraftEdit(draft, 0, kept);
	CHECK(draft.rows[0].preset.headerLines == preset.headerLines && draft.rows[0].preset.listedLines == Texts({ "[%artist%]" }));
	const SavedEdit copied = SaveEdit({ preset }, "", renamed, "Mine");
	CHECK(copied.presets.size() == 2);
	if (copied.presets.size() == 2) CHECK(copied.presets[1].headerLines == preset.headerLines && copied.presets[1].listedLines == Texts({ "[%artist%]" }));
}

} // namespace

void RunGroupValuesTests() {
	TextValuesListThreeAndCountTheRest();
	ManyValuesKeepTheOrderTheyWereMetIn();
	EveryTextValueShowsWhenAsked();
	WholeNumbersListInOrderAndRunAsARange();
	ABitrateRunsAsARangeFromTwoValues();
	LengthsAndSizesReadAsFoobar2000WritesThem();
	TheSumsGiveTheValuesOfAnyRunOfTracks();
	GroupFieldsGiveTheirTexts();
	TheDefaultRightEndShowsWhatTheSummaryShowed();
	TheFieldsOfAPatternAreFoundWhateverTheirCase();
	TheDefaultPresetsUseNoGroupField();
	ALineWithNothingThatSplitsHasNothingToChoose();
	AListedLineLeavesTheCoverKey();
	AListedLineShowsTheValuesOfItsCover();
	ABitrateShowsItsRangeWhereverItIs();
	TheGroupFieldsOfACoverLineShowOnce();
	APlanListsOnlyWhatChangesFromTrackToTrack();
	TheRightEndsShowTheValuesOfTheirGroup();
	EachHeaderLineShowsItsOwnRightEnd();
	AHeaderOrLabelWithAGroupFieldShowsItsValue();
	ASectionRunsFromItsLabelToTheNext();
	ARenameOrACopyKeepsTheRightEndsAndListedLines();
}
