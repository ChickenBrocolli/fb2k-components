#pragma once

#include <vector>

// A made-up track of the sample albums (sample_albums.cpp): tags and technical info alone, no file. Patterns are
// formatted from them as foobar2000 formats a file's info.
struct SampleTrack {
	file_info_impl info;
	playable_location_impl location;
	// Which sample album, for its cover.
	size_t album = 0;
};

// A track the preset editor's preview shows: one of the active playlist, or one of the sample albums.
struct PreviewTrack {
	PreviewTrack() = default;
	PreviewTrack(metadb_handle_ptr track) : handle(std::move(track)) {}
	explicit PreviewTrack(const SampleTrack* track) : sample(track) {}

	metadb_handle_ptr handle;
	// Kept for as long as the component runs.
	const SampleTrack* sample = nullptr;

	double Length() const { return sample ? sample->info.get_length() : handle.is_valid() ? handle->get_length() : 0; }
};

using PreviewTracks = std::vector<PreviewTrack>;
