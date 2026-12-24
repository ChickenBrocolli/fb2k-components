#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "check.h"
#include "groups/group_keys.h"
#include "groups/group_model.h"
#include "preset_editor/sample_album_list.h"
#include "test_format.h"

namespace {

struct Songs {
	std::vector<test_format::Track> tracks;
	// The album in SampleAlbumList each track is of.
	std::vector<size_t> albums;
};

Songs AllSongs() {
	Songs songs;
	const std::vector<SampleAlbum>& albums = SampleAlbumList();
	for (size_t album = 0; album < albums.size(); ++album) {
		for (size_t index = 0; index < albums[album].songs.size(); ++index) {
			test_format::Track track;
			for (const auto& [name, value] : SampleSongTags(albums[album], index)) track[name] = value;
			const SampleSong& song = albums[album].songs[index];
			track["codec"] = albums[album].codec;
			track["bitrate"] = std::to_string(song.bitrate);
			track["samplerate"] = std::to_string(song.sampleRate ? song.sampleRate : albums[album].sampleRate);
			songs.tracks.push_back(track);
			songs.albums.push_back(album);
		}
	}
	return songs;
}

// The samples grouped by a preset of the component, as the preview groups them.
GroupModel GroupedBy(const char* presetName, const Songs& songs) {
	const std::vector<GroupPreset> presets = DefaultGroupPresets();
	const auto preset = std::find_if(presets.begin(), presets.end(), [&](const GroupPreset& each) { return each.name == presetName; });
	const BlockKeyPlan plan = PlanBlockKey(*preset);
	GroupModel::Keys headers;
	GroupModel::Keys blocks;
	std::vector<GroupModel::Keys> labels(preset->labelLines.size());
	for (const test_format::Track& track : songs.tracks) {
		std::vector<std::string> lines;
		for (const HeaderLine& line : preset->headerLines) lines.push_back(test_format::Format(line.pattern, track));
		headers.push_back(JoinKeyParts(lines));
		blocks.push_back(BlockKey(plan, [&](size_t pattern) { return test_format::Format(plan.patterns[pattern], track, true); }));
		for (size_t level = 0; level < labels.size(); ++level) labels[level].push_back(test_format::Format(preset->labelLines[level].pattern, track));
	}
	GroupModel model;
	model.Rebuild(headers, blocks, labels, preset->hideUniformLabels);
	return model;
}

size_t AlbumNamed(const char* name) {
	const std::vector<SampleAlbum>& albums = SampleAlbumList();
	return static_cast<size_t>(std::find_if(albums.begin(), albums.end(), [&](const SampleAlbum& album) { return std::string(album.album) == name; }) - albums.begin());
}

size_t FirstTrackOf(const Songs& songs, size_t album) {
	return static_cast<size_t>(std::find(songs.albums.begin(), songs.albums.end(), album) - songs.albums.begin());
}

size_t TracksOfHeader(const GroupModel& model, size_t track) {
	const size_t header = model.AlbumIndexOf(track);
	return (header + 1 < model.AlbumCount() ? model.AlbumAt(header + 1).firstItem : model.ItemCount()) - model.AlbumAt(header).firstItem;
}

size_t CoversOfHeader(const GroupModel& model, size_t track) {
	const size_t header = model.AlbumIndexOf(track);
	return model.AlbumBlockEnd(header) - model.AlbumAt(header).firstBlock;
}

void EverySongHasAFileOfItsOwn() {
	std::set<std::string> paths;
	for (const SampleAlbum& album : SampleAlbumList()) {
		for (size_t index = 0; index < album.songs.size(); ++index) paths.insert(SampleSongPath(album, index));
	}
	CHECK(SampleAlbumList().size() == 13u);
	CHECK(paths.size() == 124u && AllSongs().tracks.size() == 124u);
}

// The name and the folder as foobar2000 reads them out of the path of a file on a disk: after the last backslash and
// without the extension, and between the last two.
void AFilesNameAndFolderAreReadFromItsPath() {
	const SampleAlbum& demos = SampleAlbumList()[AlbumNamed("Untitled Demos")];
	const std::string path = SampleSongPath(demos, 0);
	CHECK(path.starts_with("file://"));
	const size_t name = path.rfind('\\') + 1;
	CHECK(path.substr(name, path.rfind('.') - name) == "demo_take3");
	const size_t folder = path.rfind('\\', name - 2) + 1;
	CHECK(path.substr(folder, name - 1 - folder) == "Untitled Demos");
	// No name holds what a file's name on Windows cannot, which would make folders of its own.
	for (const SampleAlbum& album : SampleAlbumList()) {
		for (size_t index = 0; index < album.songs.size(); ++index) {
			CHECK(SampleSongPath(album, index).substr(std::string("file://C:").size()).find_first_of("/:*?\"<>|") == std::string::npos);
		}
	}
}

// Grouped by artist, the albums of one artist lie together: one header over the three, and one over the two.
void AlbumsOfOneArtistShareTheArtistsHeader() {
	const Songs songs = AllSongs();
	const GroupModel model = GroupedBy("Artist / Cover", songs);
	const size_t coast = FirstTrackOf(songs, AlbumNamed("Driftwood"));
	CHECK(TracksOfHeader(model, coast) == 28u && CoversOfHeader(model, coast) == 3u);
	const size_t lind = FirstTrackOf(songs, AlbumNamed("Long Way Home"));
	CHECK(TracksOfHeader(model, lind) == 16u && CoversOfHeader(model, lind) == 2u);
}

void TwoAlbumsOfOneNameMixUnderTheAlbumsName() {
	const Songs songs = AllSongs();
	const size_t hits = FirstTrackOf(songs, AlbumNamed("Greatest Hits"));
	CHECK(TracksOfHeader(GroupedBy("Album", songs), hits) == 12u);
	CHECK(TracksOfHeader(GroupedBy("Artist - Album / Cover", songs), hits) == 6u);
}

// The album whose sound quality changes midway splits its cover where the sample rate shows beside it.
void AChangeOfQualitySplitsTheCover() {
	const Songs songs = AllSongs();
	const size_t live = FirstTrackOf(songs, AlbumNamed("Live at the Grand Hall"));
	const GroupModel model = GroupedBy("Album", songs);
	CHECK(TracksOfHeader(model, live) == 9u && CoversOfHeader(model, live) == 2u);
	CHECK(CoversOfHeader(GroupedBy("Artist - Album / Cover", songs), live) == 1u);
}

void TwoDiscsShowTheirLabels() {
	const Songs songs = AllSongs();
	const GroupModel model = GroupedBy("Album / Disc", songs);
	const size_t home = FirstTrackOf(songs, AlbumNamed("Long Way Home"));
	CHECK(model.LabelLinesOf(home).size() == 1u && model.LabelLinesOf(home)[0].text == "Disc 1");
	CHECK(model.LabelLinesOf(home + 7).size() == 1u && model.LabelLinesOf(home + 7)[0].text == "Disc 2");
	CHECK(songs.tracks[home + 7].at("tracknumber") == "1");
}

// Without tags no header, label or line has anything to show.
void SongsWithoutTagsGroupUnderAnEmptyHeader() {
	const Songs songs = AllSongs();
	const size_t demos = FirstTrackOf(songs, AlbumNamed("Untitled Demos"));
	for (const char* preset : { "Artist / Cover", "Album", "Artist - Album / Cover" }) {
		const GroupModel model = GroupedBy(preset, songs);
		CHECK(TracksOfHeader(model, demos) == 3u && model.AlbumAt(model.AlbumIndexOf(demos)).key.empty());
	}
}

void OneSongHasAGuest() {
	const Songs songs = AllSongs();
	const size_t lights = FirstTrackOf(songs, AlbumNamed("Harbor Lights"));
	size_t guests = 0;
	for (size_t track = lights; track < lights + 12; ++track) guests += songs.tracks[track].at("artist") != songs.tracks[track].at("album artist");
	CHECK(guests == 1u);
}

} // namespace

void RunSampleAlbumListTests() {
	EverySongHasAFileOfItsOwn();
	AFilesNameAndFolderAreReadFromItsPath();
	AlbumsOfOneArtistShareTheArtistsHeader();
	TwoAlbumsOfOneNameMixUnderTheAlbumsName();
	AChangeOfQualitySplitsTheCover();
	TwoDiscsShowTheirLabels();
	SongsWithoutTagsGroupUnderAnEmptyHeader();
	OneSongHasAGuest();
}
