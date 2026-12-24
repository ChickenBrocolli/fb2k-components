#include "check.h"

#include <string>
#include <vector>

#include "groups/cover_lines.h"
#include "groups/info_lines.h"

namespace {

using Entries = std::vector<std::string>;

const std::string kAlbumDiscCover = "[%artist%]|Year    [%date%]|Codec  [%codec%]|Bitrate  [%bitrate%]kbps|Sample [%samplerate%]Hz|[%comment%]";

// The lines of a shipped preset stand for items, whatever label text they carry.
void PatternLinesStoodForItems() {
	Entries entries;
	for (const std::string& line : SplitCoverText(kAlbumDiscCover).lines) entries.push_back(EntryOfPatternLine(line));
	CHECK(entries == Entries({ "@artist", "@date", "@codec", "@bitrate", "@samplerate", "@comment" }));
	// A '|' inside brackets cuts the pattern too; each line still names one field.
	entries.clear();
	for (const std::string& line : SplitCoverText("[%album%|][%date%|][%genre%]").lines) entries.push_back(EntryOfPatternLine(line));
	CHECK(entries == Entries({ "@album", "@date", "@genre" }));
}

// A line with two fields, or a field not in the list, is kept as it is written.
void OtherLinesAreKeptAsTheyAre() {
	CHECK(EntryOfPatternLine("%tracknumber%/%totaltracks%") == "%tracknumber%/%totaltracks%");
	CHECK(EntryOfPatternLine("Mood [%mood%]") == "Mood [%mood%]");
	CHECK(EntryOfPatternLine("100%% sure") == "100%% sure");
}

void EveryItemIsFound() {
	for (const InfoItem& item : InfoItems()) CHECK(InfoItemOfEntry(InfoItemEntry(item)) == &item);
	CHECK(InfoItemOfEntry("@nothing") == nullptr);
	CHECK(InfoItemOfEntry("[%date%]") == nullptr);
}

// The letter case of the name does not matter; a preset with an empty list has one.
void OldListsAreFoundByPresetName() {
	const PresetLists choices = ParsePresetLists("Album / Disc\t@date\tMood [%mood%]\nArtist / Cover\n\t@codec\n");
	CHECK(choices.size() == 2);
	CHECK(ListOfPreset(choices, "album / disc") == Entries({ "@date", "Mood [%mood%]" }));
	CHECK(ListOfPreset(choices, "Artist / Cover") == Entries());
	CHECK(!ListOfPreset(choices, "Album"));
}

// A line cut out of a pattern stands alone, so it shows its own value when an earlier line gives nothing.
void APatternLineStandsAlone() {
	CHECK(WholePatternOf("Mood [%mood%]") == std::optional<std::string>("Mood [%mood%]"));
	CHECK(WholePatternOf("][%mood%]") == std::optional<std::string>("[%mood%]"));
	CHECK(WholePatternOf("[%album%") == std::optional<std::string>("[%album%]"));
	CHECK(WholePatternOf("'['[%mood%]']'") == std::optional<std::string>("'['[%mood%]']'"));
	CHECK(WholePatternOf("$if(%a%,x") == std::nullopt);
	CHECK(WholePatternOf("y)") == std::nullopt);
	CHECK(WholePatternOf("'open") == std::nullopt);
}

} // namespace

void RunInfoLinesTests() {
	APatternLineStandsAlone();
	PatternLinesStoodForItems();
	OtherLinesAreKeptAsTheyAre();
	EveryItemIsFound();
	OldListsAreFoundByPresetName();
}
