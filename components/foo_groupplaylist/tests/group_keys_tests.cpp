#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "groups/group_keys.h"
#include "groups/preset_migration.h"
#include "test_format.h"

namespace {

using test_format::Track;
using test_format::Format;

typedef std::optional<std::vector<std::string>> Picked;

// The key of the preset that took the info popup's choice picked (FoldPickedLines), as a preset saved with that
// choice reads now.
std::string KeyOf(const GroupPreset& preset, const Picked& picked, const Track& track) {
	const BlockKeyPlan plan = PlanBlockKey(FoldPickedLines(preset, picked));
	return BlockKey(plan, [&](size_t pattern) { return Format(plan.patterns[pattern], track); });
}

// For each track after the first, whether it starts a new cover block.
std::vector<bool> Splits(const std::vector<std::string>& keys) {
	std::vector<bool> splits;
	for (size_t index = 1; index < keys.size(); ++index) splits.push_back(keys[index] != keys[index - 1]);
	return splits;
}

std::vector<bool> SplitsOf(const GroupPreset& preset, const Picked& picked, const std::vector<Track>& tracks) {
	std::vector<std::string> keys;
	for (const Track& track : tracks) keys.push_back(KeyOf(preset, picked, track));
	return Splits(keys);
}

// The blocks of 0.12: the whole cover pattern, bitrate left out.
std::vector<bool> OldSplitsOf(const std::string& coverPattern, const std::vector<Track>& tracks) {
	std::vector<std::string> keys;
	for (const Track& track : tracks) keys.push_back(Format(coverPattern, track));
	return Splits(keys);
}

Track Song(const std::string& album, const std::string& artist, const std::string& date, const std::string& bitrate, const std::string& genre = "Rock") {
	return { { "album", album }, { "album artist", "Various" }, { "artist", artist }, { "date", date }, { "bitrate", bitrate }, { "genre", genre },
		{ "codec", "FLAC" }, { "samplerate", "44100" } };
}

// Two albums; inside the first, the track artist, the date and the genre each change once, the bitrate on every track.
std::vector<Track> Playlist() {
	Track untagged = { { "artist", "Solo" }, { "bitrate", "128" } };
	return {
		Song("Abbey Road", "Beatles", "1969", "900"),
		Song("Abbey Road", "Beatles", "1969", "850"),
		Song("Abbey Road", "Lennon", "1969", "870"),
		Song("Abbey Road", "Lennon", "1970", "910"),
		Song("Abbey Road", "Lennon", "1970", "905", "Pop"),
		Song("Let It Be", "Lennon", "1970", "800", "Pop"),
		Song("Let It Be", "Lennon", "1970", "805", "Pop"),
		untagged,
		untagged,
	};
}

constexpr char kOldAlbumInfo[] = "[%artist%]|Year    [%date%]|Codec  [%codec%]|Bitrate  [%bitrate%]kbps|Sample [%samplerate%]Hz|[%comment%]";

void TheHeaderLinesOfAKeyKeepTheirPlaces() {
	CHECK((SplitKeyParts(JoinKeyParts({ "Beatles", "", "Abbey Road" })) == std::vector<std::string>{ "Beatles", "", "Abbey Road" }));
	CHECK(SplitKeyParts(JoinKeyParts({ "" })) == std::vector<std::string>{ "" });
	CHECK(JoinKeyParts({ "a", "b" }) != JoinKeyParts({ "ab" }));
	CHECK(JoinKeyParts({ "a", "" }) != JoinKeyParts({ "a" }));
}

void OnlyBitrateIsLeftOutOfBlockKeys() {
	CHECK(IsLeftOutOfBlockKeys("bitrate"));
	CHECK(IsLeftOutOfBlockKeys("BitRate"));
	CHECK(!IsLeftOutOfBlockKeys("bitrate_dynamic"));
	CHECK(!IsLeftOutOfBlockKeys("album"));
	CHECK(!IsLeftOutOfBlockKeys(""));
}

void AMigratedPresetWithoutPickedLinesSplitsWhereItDid() {
	const std::vector<Track> tracks = Playlist();
	for (const char* cover : { kOldAlbumInfo, "[%album%]", "[%album%|][%date%|][%genre%]", "" }) {
		for (const char* flags : { "0", "1" }) {
			const std::vector<GroupPreset> presets = MigrateOldPresets(std::string("P\ts\t[%album artist%]\t") + cover + "\t" + flags + "\n", {});
			CHECK(presets.size() == 1);
			if (presets.size() != 1) continue;
			CHECK(SplitsOf(presets[0], std::nullopt, tracks) == OldSplitsOf(cover, tracks));
		}
	}
	CHECK((OldSplitsOf(kOldAlbumInfo, tracks) == std::vector<bool>{ false, true, true, false, false, false, true, false }));
}

// 0.12 splits on the whole cover pattern whatever lines are picked, so a migrated preset that shows its text does too:
// leaving Album out of the picked lines must not merge two albums of one artist and year.
void AMigratedPresetWithPickedLinesSplitsWhereItDid() {
	const std::vector<Track> tracks = Playlist();
	const std::pair<const char*, Picked> cases[] = {
		{ "[%album%|][%date%|][%genre%]", Picked({ "@date", "@genre" }) },
		{ "[%album%|][%date%|][%genre%]", Picked({ "@genre" }) },
		{ kOldAlbumInfo, Picked({ "@date" }) },
		{ kOldAlbumInfo, Picked({ "Codec  [%codec%]" }) },
	};
	for (const auto& [cover, picked] : cases) {
		for (const char* flags : { "0", "1" }) {
			const PresetLists lists = { { "P", *picked } };
			const std::vector<GroupPreset> presets = MigrateOldPresets(std::string("P\ts\t[%album artist%]\t") + cover + "\t" + flags + "\n", lists);
			CHECK(presets.size() == 1);
			if (presets.size() != 1) continue;
			CHECK(presets[0].coverKeyPattern == cover);
			CHECK(SplitsOf(presets[0], picked, tracks) == OldSplitsOf(cover, tracks));
		}
	}
	// The two albums of one artist, year and genre that picked lines alone would put under one cover.
	const std::vector<Track> sameYear = { Song("A", "X", "1970", "900"), Song("B", "X", "1970", "900") };
	const std::vector<GroupPreset> presets = MigrateOldPresets("P\ts\t[%album artist%]\t[%album%|][%date%|][%genre%]\t1\n", { { "P", { "@date", "@genre" } } });
	CHECK(presets.size() == 1 && SplitsOf(presets[0], Picked({ "@date", "@genre" }), sameYear) == std::vector<bool>{ true });
}

// The shipped presets have the album as their cover key; the presets of 0.12 have none and split on the cover pattern.
void TheDefaultPresetsSplitWhereTheirOldCoverPatternsDid() {
	const std::vector<Track> tracks = Playlist();
	const char* oldCovers[] = { "[%album%]", "[%album%|][%date%|][%genre%]", "[%album%]", "[%album%]", kOldAlbumInfo, kOldAlbumInfo };
	const std::vector<GroupPreset> defaults = DefaultGroupPresets();
	CHECK(defaults.size() == std::size(oldCovers));
	for (size_t index = 0; index < defaults.size() && index < std::size(oldCovers); ++index) {
		const std::vector<bool> oldSplits = OldSplitsOf(oldCovers[index], tracks);
		std::vector<bool> splits = SplitsOf(defaults[index], std::nullopt, tracks);
		if (HeaderPatterns(defaults[index]) == std::vector<std::string>{ "[%album%]" }) {
			// The header splits these at every album already, so a new cover there is no new block.
			std::vector<bool> oldWithHeader = oldSplits;
			for (size_t track = 1; track < tracks.size(); ++track) {
				const bool newHeader = Format("[%album%]", tracks[track]) != Format("[%album%]", tracks[track - 1]);
				if (newHeader) oldWithHeader[track - 1] = splits[track - 1] = true;
			}
			CHECK(splits == oldWithHeader);
		} else {
			CHECK(splits == oldSplits);
		}
	}
}

// A hidden cover text that names the track artist must not start a cover on every artist.
void APresetThatShowsThePictureAloneSplitsOnItsCoverKeyOnly() {
	const GroupPreset preset = { "P", "", { { "[%album artist%]" } }, "[%album%]", kOldAlbumInfo, CoverDisplay::Image, {} };
	CHECK((SplitsOf(preset, std::nullopt, Playlist()) == std::vector<bool>{ false, false, false, false, true, false, true, false }));
	CHECK(SplitsOf(preset, Picked({ "@artist", "@date" }), Playlist()) == SplitsOf(preset, std::nullopt, Playlist()));
}

void WithoutACoverKeyAndWithoutTextAHeaderHasOneCover() {
	const GroupPreset preset = { "P", "", { { "[%album artist%]" } }, "", kOldAlbumInfo, CoverDisplay::Image, {} };
	CHECK(SplitsOf(preset, std::nullopt, Playlist()) == std::vector<bool>(8, false));
}

void ALineHiddenInThePopupDoesNotSplit() {
	const GroupPreset preset = { "P", "", { { "[%album artist%]" } }, "[%album%]", kOldAlbumInfo, CoverDisplay::ImageAndText, {} };
	// Only the year shows: the track artist changes at the third track and splits nothing.
	CHECK((SplitsOf(preset, Picked({ "@date" }), Playlist()) == std::vector<bool>{ false, false, true, false, true, false, true, false }));
	// A line kept as it is written in the pattern counts the same way.
	const GroupPreset mood = { "P", "", { { "[%album artist%]" } }, "[%album%]", "[%artist%]|Released [%date%] here", CoverDisplay::ImageAndText, {} };
	CHECK(SplitsOf(mood, Picked({ "Released [%date%] here" }), Playlist()) == SplitsOf(preset, Picked({ "@date" }), Playlist()));
	CHECK(SplitsOf(mood, Picked({ "@artist" }), Playlist()) != SplitsOf(preset, Picked({ "@date" }), Playlist()));
}

void AnItemAddedInThePopupSplits() {
	const GroupPreset preset = { "P", "", { { "[%album artist%]" } }, "[%album%]", "[%album%]", CoverDisplay::ImageAndText, {} };
	CHECK((SplitsOf(preset, std::nullopt, Playlist()) == std::vector<bool>{ false, false, false, false, true, false, true, false }));
	CHECK((SplitsOf(preset, Picked({ "@album", "@genre" }), Playlist()) == std::vector<bool>{ false, false, false, true, true, false, true, false }));
}

void TextAloneSplitsAsPictureAndText() {
	GroupPreset preset = { "P", "", { { "[%album artist%]" } }, "[%album%]", kOldAlbumInfo, CoverDisplay::ImageAndText, {} };
	const std::vector<bool> withPicture = SplitsOf(preset, Picked({ "@date" }), Playlist());
	preset.coverDisplay = CoverDisplay::Text;
	CHECK(SplitsOf(preset, Picked({ "@date" }), Playlist()) == withPicture);
}

// Every track of the list has its own bitrate.
void BitrateNeverSplits() {
	const std::vector<Track> tracks = { Song("A", "X", "2000", "900"), Song("A", "X", "2000", "850"), Song("A", "X", "2000", "320") };
	const GroupPreset preset = { "P", "", { { "[%album%]" } }, "[%album%][%bitrate%]", "[%artist%]|Bitrate  [%bitrate%]kbps|%bitrate%", CoverDisplay::ImageAndText, {} };
	CHECK(SplitsOf(preset, std::nullopt, tracks) == std::vector<bool>(2, false));
	CHECK(SplitsOf(preset, Picked({ "@bitrate", "Bitrate  [%bitrate%]kbps", "%bitrate%" }), tracks) == std::vector<bool>(2, false));
	// The test's own formatter does see the bitrate when it is not asked for a key.
	CHECK(Format("[%bitrate%]", tracks[0], false) != Format("[%bitrate%]", tracks[1], false));
}

// A '|' inside quotes cuts the quote in two, so neither line is a pattern of its own: each counts by its place in the
// formatted cover text.
void ALineThatCannotStandAloneCountsByItsPlaceInTheCoverText() {
	const GroupPreset preset = { "P", "", { { "[%album artist%]" } }, "", "[%artist%]|'by|on' [%date%]", CoverDisplay::ImageAndText, {} };
	const BlockKeyPlan plan = PlanBlockKey(FoldPickedLines(preset, Picked({ "on' [%date%]" })));
	CHECK(plan.parts.size() == 2);
	if (plan.parts.size() != 2) return;
	CHECK(plan.parts[1].line == std::optional<size_t>(2));
	CHECK(plan.patterns[plan.parts[1].pattern] == preset.coverPattern);
	CHECK((SplitsOf(preset, Picked({ "on' [%date%]" }), Playlist()) == std::vector<bool>{ false, false, true, false, false, false, true, false }));
}

void ReorderedLinesSplitTheSame() {
	const GroupPreset preset = { "P", "", { { "[%album artist%]" } }, "[%album%]", kOldAlbumInfo, CoverDisplay::ImageAndText, {} };
	CHECK(SplitsOf(preset, Picked({ "@date", "@genre", "Codec  [%codec%]" }), Playlist()) == SplitsOf(preset, Picked({ "@genre", "Codec  [%codec%]", "@date" }), Playlist()));
}

void APickedLineNoLongerInThePatternCountsForNothing() {
	const GroupPreset preset = { "P", "", { { "[%album artist%]" } }, "[%album%]", "[%artist%]", CoverDisplay::ImageAndText, {} };
	CHECK(PlanBlockKey(FoldPickedLines(preset, Picked({ "Mood [%mood%]" }))).parts.size() == 1);
	CHECK(ResolveCoverLines(FoldPickedLines(preset, Picked({ "Mood [%mood%]", "@date" }))).lines.size() == 1);
}

} // namespace

void RunGroupKeysTests() {
	TheHeaderLinesOfAKeyKeepTheirPlaces();
	OnlyBitrateIsLeftOutOfBlockKeys();
	AMigratedPresetWithoutPickedLinesSplitsWhereItDid();
	AMigratedPresetWithPickedLinesSplitsWhereItDid();
	TheDefaultPresetsSplitWhereTheirOldCoverPatternsDid();
	APresetThatShowsThePictureAloneSplitsOnItsCoverKeyOnly();
	WithoutACoverKeyAndWithoutTextAHeaderHasOneCover();
	ALineHiddenInThePopupDoesNotSplit();
	AnItemAddedInThePopupSplits();
	TextAloneSplitsAsPictureAndText();
	BitrateNeverSplits();
	ALineThatCannotStandAloneCountsByItsPlaceInTheCoverText();
	APickedLineNoLongerInThePatternCountsForNothing();
	ReorderedLinesSplitTheSame();
}
