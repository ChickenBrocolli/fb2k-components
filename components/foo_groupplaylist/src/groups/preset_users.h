#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "common/short_list.h"
#include "groups/group_preset.h"

// Standard library only, so the unit tests build without the foobar2000 SDK.

// Which playlists show each preset, for the Playlists column of the Groups page.

// A playlist and the preset picked for it, as the panels read it (PlaylistView::ApplyPlaylistPreset).
struct PlaylistGrouping {
	std::string name;
	// The saved name of the preset picked for the playlist, or kUngroupedPresetMark for None. None when never picked.
	std::optional<std::string> picked;
	// The row chosen for the playlist on the Groups page and not applied yet (PresetDraft::choices). It wins over picked.
	std::optional<size_t> chosenRow;
};

struct PresetUsers {
	// The playlists that picked this preset for themselves, in playlist order, the active playlist first.
	std::vector<std::string> names;
	bool activeFirst = false;
	// The preset is the panels' default, which every playlist with no preset of its own shows.
	bool isDefault = false;
	// The active playlist has no preset of its own and shows this one as the default.
	bool activeFollows = false;
};

// One entry per row. savedNames: the name each row is saved under, empty for a row not saved yet. defaultPreset: the
// panels' default, which a playlist with no preset of its own shows; none when it is None, when the panels' defaults
// differ, or without a panel. perPlaylist: whether a playlist keeps the preset picked for it
// (ViewSettings::presetPerPlaylist); without it every playlist shows the default. defaultChosen: the row chosen on the
// page as the default, which the panels show until Apply saves it, so it takes defaultPreset's place.
// A playlist showing None of its own is in no entry.
inline std::vector<PresetUsers> PresetUsersOf(const std::vector<std::string>& savedNames, const std::vector<PlaylistGrouping>& playlists,
                                              std::optional<size_t> active, const std::optional<std::string>& defaultPreset, bool perPlaylist,
                                              std::optional<size_t> defaultChosen = std::nullopt) {
	std::vector<GroupPreset> saved(savedNames.size());
	for (size_t index = 0; index < savedNames.size(); ++index) saved[index].name = savedNames[index];
	// As a panel finds a preset by name. A preset picked but not saved any more leaves the playlist with the default.
	const auto rowOf = [&](const std::string& name) -> std::optional<size_t> {
		const std::optional<size_t> row = FindPresetByName(saved, name);
		return row && !savedNames[*row].empty() ? row : std::nullopt;
	};
	const auto inRows = [&](std::optional<size_t> row) { return row && *row < savedNames.size() ? row : std::nullopt; };
	const std::optional<size_t> defaultRow = inRows(defaultChosen) ? defaultChosen : defaultPreset ? rowOf(*defaultPreset) : std::nullopt;
	std::vector<PresetUsers> users(savedNames.size());
	if (defaultRow) users[*defaultRow].isDefault = true;
	for (size_t index = 0; index < playlists.size(); ++index) {
		const PlaylistGrouping& playlist = playlists[index];
		const bool isActive = active == index;
		std::optional<size_t> own;
		if (perPlaylist && inRows(playlist.chosenRow)) {
			own = playlist.chosenRow;
		} else if (perPlaylist && playlist.picked) {
			if (*playlist.picked == kUngroupedPresetMark) continue;
			own = rowOf(*playlist.picked);
		}
		if (!own) {
			if (isActive && defaultRow) users[*defaultRow].activeFollows = true;
			continue;
		}
		PresetUsers& entry = users[*own];
		if (isActive) {
			entry.names.insert(entry.names.begin(), playlist.name);
			entry.activeFirst = true;
		} else {
			entry.names.push_back(playlist.name);
		}
	}
	return users;
}

// The Playlists text of a row, and the part of it in bold: what the active playlist shows. from and to count bytes of
// text; an empty part is none.
struct PresetUsersLine {
	std::string text;
	size_t boldFrom = 0;
	size_t boldTo = 0;
};

// "(default), OST, Jazz, Classical +17": the default's word on the default's row, then three names at most of the
// playlists that picked the preset, then how many more. Empty for a preset no playlist shows.
inline PresetUsersLine PresetUsersText(const PresetUsers& users, const std::string& defaultWord) {
	PresetUsersLine line;
	if (users.isDefault) {
		line.text = defaultWord;
		if (users.activeFollows) line.boldTo = line.text.size();
	}
	if (users.names.empty()) return line;
	if (!line.text.empty()) line.text += ", ";
	if (users.activeFirst) {
		line.boldFrom = line.text.size();
		line.boldTo = line.boldFrom + users.names.front().size();
	}
	line.text += ShortList(users.names, 3);
	return line;
}
