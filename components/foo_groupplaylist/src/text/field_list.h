#pragma once

#include <cctype>
#include <cstddef>
#include <iterator>
#include <string_view>

// The fields the field menu, the field list and the preset editor offer, with their names, in one place: the panel names
// a cover text line after its first field with the same names (cover_line_name.h).
// Standard library only, so the unit tests build without the foobar2000 SDK.

namespace field_list {

// The labels and descriptions are English; the menu and the editor show them in the current language (ui_text.h). A
// description is one short line of what the field gives, on a line of its own so tools\check-ui-text.ps1 finds it.
struct FieldEntry {
	const char* label;
	const char* text;
	const char* description;
};

struct FieldGroup {
	const char* label;
	const FieldEntry* entries;
	size_t count;
};

inline constexpr FieldEntry kTagFields[] = {
	{ "Artist", "%artist%",
	  "The artist of the track." }, // ui-text
	{ "Album artist", "%album artist%",
	  "The artist of the whole album. Stays the same across an album even when track artists differ." }, // ui-text
	{ "Album", "%album%",
	  "The name of the album the track is on." }, // ui-text
	{ "Title", "%title%",
	  "The title of the track; the file name when the tag is empty." }, // ui-text
	{ "Track number", "%tracknumber%",
	  "The track's place on its album, in two digits: 01, 02 and so on." }, // ui-text
	{ "Disc number", "%discnumber%",
	  "Which disc of the album the track is on." }, // ui-text
	{ "Date", "%date%",
	  "The date from the tag, often only the year." }, // ui-text
	{ "Genre", "%genre%",
	  "The genre from the tag." }, // ui-text
	{ "Composer", "%composer%",
	  "The composer from the tag." }, // ui-text
	{ "Comment", "%comment%",
	  "The comment from the tag." }, // ui-text
};

inline constexpr FieldEntry kAudioFields[] = {
	{ "Length", "%length%",
	  "How long the track plays, as minutes and seconds." }, // ui-text
	{ "Codec", "%codec%",
	  "The audio format, such as FLAC or MP3." }, // ui-text
	{ "Bitrate (kbps)", "%bitrate%",
	  "How much data a second of audio takes, in kilobits (kbps)." }, // ui-text
	{ "Sample rate (Hz)", "%samplerate%",
	  "Samples per second, in Hz, such as 44100." }, // ui-text
	{ "Channels", "%channels%",
	  "How many channels: mono, stereo and so on." }, // ui-text
	{ "Bits per sample", "%__bitspersample%",
	  "The bit depth stored in the file, such as 16 or 24. Only some formats have it." }, // ui-text
};

inline constexpr FieldEntry kFileFields[] = {
	{ "File name", "%filename%",
	  "The file's name without its folder and extension." }, // ui-text
	{ "File name with extension", "%filename_ext%",
	  "The file's name with its extension, without the folder." }, // ui-text
	{ "Folder name", "%directoryname%",
	  "The name of the folder the file is in." }, // ui-text
	{ "Full path", "%path%",
	  "The whole path of the file. To sort, use File path." }, // ui-text
	{ "File path", "%path_sort%",
	  "The file's path made for sorting: tracks inside one file keep their order." }, // ui-text
	{ "File size", "%filesize_natural%",
	  "The file's size in KB, MB and so on." }, // ui-text
};

// The fields of the Playback Statistics component, then GroupPlaylist's own of a track (track_store.h). In brackets, so
// a column shows nothing, not "?", without a value.
inline constexpr FieldEntry kStatisticsFields[] = {
	{ "Play count", "[%play_count%]",
	  "How many times the track was played. Needs the Playback Statistics component." }, // ui-text
	{ "Rating (number)", "[%rating%]",
	  "The rating as a number from 1 to 5. Needs the Playback Statistics component." }, // ui-text
	{ "Rating (stars)", "$if(%rating%,$repeat($char(9733),%rating%)$repeat($char(9734),$sub(5,%rating%)),)",
	  "The rating drawn as five stars. Needs the Playback Statistics component." }, // ui-text
	{ "First played", "[%first_played%]",
	  "When the track was first played. Needs the Playback Statistics component." }, // ui-text
	{ "Last played", "[%last_played%]",
	  "When the track was last played. Needs the Playback Statistics component." }, // ui-text
	{ "Added to library", "[%added%]",
	  "When the track was added to the library. Needs the Playback Statistics component." }, // ui-text
	{ "Liked", "[%gp_liked%]",
	  "1 when you like the track, from the GroupPlaylist store. Empty when only the file's LOVED tag has the like." }, // ui-text
	{ "Date liked", "[%gp_liked_date%]",
	  "When you liked the track, from the GroupPlaylist store. Empty when only the file's LOVED tag has the like." }, // ui-text
};

inline constexpr FieldEntry kReplayGainFields[] = {
	{ "Track gain", "%replaygain_track_gain%",
	  "The ReplayGain volume change for this track, in dB." }, // ui-text
	{ "Album gain", "%replaygain_album_gain%",
	  "The ReplayGain volume change for the whole album, in dB." }, // ui-text
	{ "Track peak", "%replaygain_track_peak%",
	  "The track's loudest sample, found by the ReplayGain scan." }, // ui-text
	{ "Album peak", "%replaygain_album_peak%",
	  "The album's loudest sample, found by the ReplayGain scan." }, // ui-text
};

inline constexpr FieldEntry kPlaylistFields[] = {
	{ "Playing mark", "$if(%isplaying%,$char(9654),)",
	  "A play sign on the track that is playing, nothing on the others." }, // ui-text
	{ "Position in playlist", "%list_index%",
	  "The track's number in the playlist, padded with zeros." }, // ui-text
};

// GroupPlaylist's own fields (group_values.h): the values of the header, cover or label section a line stands in.
inline constexpr FieldEntry kGroupValueFields[] = {
	{ "Tracks", "[%gp_tracks%]",
	  "How many tracks the group has, as \"12 tracks\"." }, // ui-text
	{ "Track count", "[%gp_track_count%]",
	  "How many tracks the group has, as a number alone." }, // ui-text
	{ "Total length", "[%gp_length%]",
	  "How long the group's tracks play together." }, // ui-text
	{ "Average bitrate (kbps)", "[%gp_bitrate%]",
	  "The group's bitrate, averaged over its playing time, in kbps." }, // ui-text
	{ "Total size", "[%gp_size%]",
	  "How much space the group's files take." }, // ui-text
	{ "Total plays", "[%gp_playcount%]",
	  "How many times the group's tracks were played in all. Needs the Playback Statistics component." }, // ui-text
};

inline constexpr FieldEntry kSyntaxPieces[] = {
	{ "Hide when empty: [ ... ]", "[]",
	  "What is inside shows only when a field in it has a value." }, // ui-text
	{ "Line break in a cover text: |", "|",
	  "Starts a new line in the text beside the cover." }, // ui-text
};

inline constexpr FieldGroup kFieldGroups[] = {
	{ "Tags", kTagFields, std::size(kTagFields) },
	{ "Audio", kAudioFields, std::size(kAudioFields) },
	{ "File", kFileFields, std::size(kFileFields) },
	{ "Playback statistics", kStatisticsFields, std::size(kStatisticsFields) },
	{ "ReplayGain", kReplayGainFields, std::size(kReplayGainFields) },
	{ "Playlist", kPlaylistFields, std::size(kPlaylistFields) },
	{ "Whole group", kGroupValueFields, std::size(kGroupValueFields) },
	{ "Syntax", kSyntaxPieces, std::size(kSyntaxPieces) },
};

inline bool SameFieldName(std::string_view a, std::string_view b) {
	if (a.size() != b.size()) return false;
	for (size_t index = 0; index < a.size(); ++index) {
		if (std::tolower(static_cast<unsigned char>(a[index])) != std::tolower(static_cast<unsigned char>(b[index]))) return false;
	}
	return true;
}

// The entry whose pattern is the field alone, "%field%" or "[%field%]"; null for a field the list does not have.
inline const FieldEntry* EntryOfField(std::string_view field) {
	for (const FieldGroup& group : kFieldGroups) {
		for (size_t index = 0; index < group.count; ++index) {
			std::string_view text = group.entries[index].text;
			if (text.size() > 2 && text.front() == '[' && text.back() == ']') text = text.substr(1, text.size() - 2);
			if (text.size() > 2 && text.front() == '%' && text.back() == '%' && SameFieldName(text.substr(1, text.size() - 2), field)) return &group.entries[index];
		}
	}
	return nullptr;
}

} // namespace field_list
