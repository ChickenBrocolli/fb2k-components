#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

// The sample albums of the preset editor's preview, as words and numbers; sample_albums.cpp makes tracks of them and
// draws their covers. All names are made up. Standard library only, for the unit tests.
//
// Each album is there for a way of grouping it shows or breaks: albums of one artist side by side, a guest on one song,
// two discs, various artists, a sound quality that changes midway, an album longer than the preview, two albums of one
// name, Korean, no tags at all, names too long for the place they get.

struct SampleSong {
	const char* title;
	int seconds;
	int bitrate;
	// Empty or 0 for the album's.
	const char* artist = "";
	const char* genre = "";
	int sampleRate = 0;
	int bits = 0;
};

struct SampleAlbum {
	const char* album;
	const char* albumArtist;
	const char* date;
	const char* genre;
	const char* label;
	const char* codec;
	const char* extension;
	int sampleRate;
	// 0 for a lossy codec.
	int bits;
	std::vector<SampleSong> songs;
	// The songs of each disc; 0 for an album of one disc.
	size_t songsPerDisc = 0;
	// Without tags, the album's name is only its folder's and the titles only its files'.
	bool tagged = true;
};

inline const std::vector<SampleAlbum>& SampleAlbumList() {
	static const std::vector<SampleAlbum> albums = {
		{ "Driftwood", "The Quiet Coast", "2016", "Indie Folk", "Northwind Records", "FLAC", "flac", 44100, 16, {
			{ "Pebble Road", 221, 842 }, { "Tide Tables", 198, 871 }, { "A Window Facing West", 254, 803 }, { "Slack Water", 187, 764 },
			{ "The Keeper's Notebook", 276, 829 }, { "Sandpiper", 163, 858 }, { "Low Cloud", 239, 791 }, { "Boathouse Radio", 205, 912 },
			{ "Nets and Needles", 228, 884 }, { "Grey Water Morning", 301, 748 }, { "Goodnight, Lamp Room", 342, 712 } } },
		{ "Harbor Lights", "The Quiet Coast", "2019", "Indie", "Northwind Records", "FLAC", "flac", 44100, 16, {
			{ "Morning Tide", 214, 931 }, { "Lanterns", 187, 964 }, { "Salt and Rope", 242, 918 }, { "The Breakwater", 198, 902 },
			{ "Two Lamps", 233, 887, "The Quiet Coast feat. Mara Lind" }, { "Customs House", 176, 978 }, { "Gull Weather", 219, 941 },
			{ "Pier Nine", 204, 956 }, { "The Ropewalk", 261, 873 }, { "Fog Signal", 158, 826 }, { "Night Crossing", 287, 909 }, { "Last Ferry", 276, 895 } } },
		{ "Low Tide EP", "The Quiet Coast", "2020", "Indie", "Northwind Records", "FLAC", "flac", 44100, 16, {
			{ "Shell Collectors", 193, 854 }, { "Causeway", 228, 879 }, { "Bare Feet in March", 171, 836 }, { "Rock Pools", 246, 811 }, { "Turn of the Tide", 265, 798 } } },
		{ "Long Way Home", "Mara Lind", "2021-10-08", "Folk", "Fieldnote", "FLAC", "flac", 48000, 24, {
			{ "Gravel Road", 201, 1586 }, { "Two Rivers", 233, 1612 }, { "Porch Light", 189, 1547 }, { "The Neighbour's Dog", 212, 1631 },
			{ "Blue Enamel", 247, 1573 }, { "Mile Marker", 178, 1608 }, { "Wild Plum", 226, 1594 },
			{ "Northbound", 254, 1642 }, { "Kitchen Radio", 177, 1619 }, { "Letters to the Hill", 238, 1565 }, { "Snow Fence", 195, 1538 },
			{ "Borrowed Coat", 221, 1601 }, { "One More Bend", 209, 1627 }, { "Home", 312, 1559 } }, 7 },
		{ "Paper Moon", "Mara Lind", "2022-02-14", "Folk", "Fieldnote", "FLAC", "flac", 48000, 24, {
			{ "Paper Moon", 218, 1604 }, { "Night Bus Window", 184, 1572 } } },
		{ "Summer Mix Vol. 3", "Various Artists", "2023", "Pop", "Sunline", "MP3", "mp3", 44100, 0, {
			{ "Neon Pool", 196, 320, "Coral Kids" }, { "Heatwave Hotline", 208, 320, "Juno Park" }, { "Paper Planes at Noon", 221, 320, "Dockside Parrots" },
			{ "Fireflies in Traffic", 183, 320, "Sol Ama" }, { "Peach Soda", 174, 320, "Ivy Kestrelle" }, { "Rooftop Weather", 202, 320, "Tangerine Ferry" },
			{ "Glow Stick", 247, 320, "Velvet Antenna", "Dance" }, { "Four in the Morning Sun", 268, 320, "Glass Tandem", "Dance" },
			{ "Palm Circuit", 254, 320, "Pocket Meridian", "Dance" }, { "Mirrorball Beach", 239, 320, "Nadia Frostholm", "Dance" }, { "Slow Motion Wave", 281, 320, "Moth Parade", "Dance" },
			{ "Sunburnt Map", 193, 320, "Lemon Cartography", "Indie Pop" }, { "Motel Ice Machine", 187, 320, "Sundial Motel", "Indie Pop" },
			{ "Bicycle Bell", 165, 320, "Tin Parasol", "Indie Pop" }, { "Postcards I Kept", 212, 320, "Oskar Wellby", "Indie Pop" }, { "Last Day of August", 243, 320, "Marlo Quince", "Indie Pop" } } },
		{ "Live at the Grand Hall", "Velmora Chamber Orchestra", "2018", "Classical", "Aurelia", "FLAC", "flac", 44100, 16, {
			{ "Overture", 412, 683 }, { "Nocturne in Blue", 365, 612 }, { "Scherzo for Six Lamps", 284, 741 }, { "Intermezzo", 197, 594 }, { "Waltz of the Ushers", 326, 706 },
			{ "Allegro (Remastered)", 298, 2874, "", "", 96000, 24 }, { "Adagio (Remastered)", 521, 2612, "", "", 96000, 24 },
			{ "Finale (Remastered)", 441, 2958, "", "", 96000, 24 }, { "Encore (Remastered)", 236, 2791, "", "", 96000, 24 } } },
		{ "Midnight Atlas OST", "Edda Varnholt", "2020", "Soundtrack", "Lantern Room", "AAC", "m4a", 48000, 0, {
			{ "Title Screen", 94, 251 }, { "The Map Unfolds", 142, 256 }, { "First Meridian", 168, 259 }, { "Village of Clocks", 187, 254 }, { "Market Theme", 121, 262 },
			{ "A Door Under the Stairs", 76, 243 }, { "Compass Rose", 153, 257 }, { "Rain on the Observatory", 204, 248 }, { "The Cartographer", 176, 255 },
			{ "Night Train South", 198, 264 }, { "Pursuit", 109, 268 }, { "Pursuit (Rooftops)", 117, 267 }, { "Safe Room", 88, 239 }, { "Lighthouse Puzzle", 132, 246 },
			{ "Desert of Glass", 215, 253 }, { "Caravan", 164, 261 }, { "Oasis at Dusk", 191, 250 }, { "The Hollow King", 183, 266 }, { "The Hollow King (Phase Two)", 206, 269 },
			{ "Aftermath", 97, 241 }, { "Letter from Home", 146, 247 }, { "Frozen Harbor", 172, 252 }, { "Aurora", 158, 249 }, { "The Last Page", 139, 254 },
			{ "Edge of the Map", 224, 263 }, { "Midnight", 248, 258 }, { "Credits", 312, 256 }, { "Title Screen (Piano)", 101, 238 } } },
		{ "Greatest Hits", "Coral Kids", "2014", "Pop", "Sunline", "FLAC", "flac", 44100, 16, {
			{ "Reef Party", 189, 1012 }, { "Snorkel", 176, 987 }, { "Bright Side Up", 204, 1031 }, { "Jelly Shoes", 168, 996 }, { "Tide Me Over", 213, 1008 }, { "Neon Pool (Early Version)", 201, 974 } } },
		{ "Greatest Hits", "Juno Park", "2017", "Synth-Pop", "Parkside", "MP3", "mp3", 44100, 0, {
			{ "Satellite Kiss", 226, 247 }, { "Phone Booth", 198, 239 }, { "Arcade After Dark", 243, 256 }, { "Plastic Orchid", 211, 244 }, { "Zero Gravity Heart", 235, 251 }, { "Say It in Morse", 187, 236 } } },
		{ "여름의 끝", "하늘색 우체통", "2022-08-31", "인디", "구름상회", "FLAC", "flac", 44100, 16, {
			{ "첫차", 203, 921 }, { "수박 반쪽", 178, 947 }, { "소나기 예보", 224, 905 }, { "옥상의 빨래", 196, 933 }, { "느린 엽서", 251, 862 },
			{ "매미가 멈춘 날", 217, 894 }, { "막차를 보내고", 238, 878 }, { "여름의 끝", 284, 916 } } },
		{ "Untitled Demos", "", "", "", "", "MP3", "mp3", 44100, 0, {
			{ "demo_take3", 142, 192 }, { "idea 2 (rough)", 96, 192 }, { "voice memo 0412", 63, 128 } }, 0, false },
		{ "Songs from the Far Side of an Endless and Remarkably Long Afternoon (Expanded Edition)", "Pale Comet", "2016", "Ambient", "Slow Orbit Tapes", "FLAC", "flac", 44100, 16, {
			{ "A Very Slow Walk Along the Shore While the Light Keeps Changing Behind the Hills", 538, 641 }, { "Interlude", 74, 587 },
			{ "Everything We Meant to Say Before the Evening Train Pulled Out of the Station (Extended)", 615, 668 },
			{ "The Sound the House Makes When Everyone Has Gone to Bed and the Rain Has Finally Stopped", 702, 609 } } },
	};
	return albums;
}

// The tags of a song, by their names in foobar2000: none on an album without tags.
inline std::vector<std::pair<const char*, std::string>> SampleSongTags(const SampleAlbum& album, size_t index) {
	std::vector<std::pair<const char*, std::string>> tags;
	if (!album.tagged) return tags;
	const SampleSong& song = album.songs[index];
	tags = { { "album", album.album }, { "album artist", album.albumArtist }, { "artist", *song.artist ? song.artist : album.albumArtist }, { "date", album.date },
	         { "genre", *song.genre ? song.genre : album.genre }, { "label", album.label }, { "title", song.title } };
	if (album.songsPerDisc == 0) {
		tags.push_back({ "tracknumber", std::to_string(index + 1) });
		return tags;
	}
	tags.push_back({ "tracknumber", std::to_string(index % album.songsPerDisc + 1) });
	tags.push_back({ "discnumber", std::to_string(index / album.songsPerDisc + 1) });
	tags.push_back({ "totaldiscs", std::to_string((album.songs.size() + album.songsPerDisc - 1) / album.songsPerDisc) });
	return tags;
}

// Where a song would be, in its artist's and its album's folder; nothing opens it. foobar2000 reads the file name (shown
// for a song without a title) and the folder out of the path by the rules of its protocol's file system, so it is a path
// on a disk: with a protocol of no file system the whole path would be the name.
inline std::string SampleSongPath(const SampleAlbum& album, size_t index) {
	const std::string file = album.tagged ? std::to_string(index + 1) : std::string(album.songs[index].title);
	return "file://C:\\Music\\" + (*album.albumArtist ? std::string(album.albumArtist) + "\\" : std::string()) + album.album + "\\" + file + "." + album.extension;
}
