#pragma once

// Whether the playlist takes a change of this kind (playlist_lock::filter_add, filter_remove, filter_reorder): an
// autoplaylist or another locked playlist refuses some.
inline bool PlaylistAllows(t_size playlist, t_uint32 lockFilter) {
	return (playlist_manager::get()->playlist_lock_get_filter_mask(playlist) & lockFilter) == 0;
}

// The same for the active playlist. The panel asks before it backs up the playlist for undo, so a refused change leaves
// no undo step behind.
inline bool ActivePlaylistAllows(t_uint32 lockFilter) {
	return (playlist_manager::get()->activeplaylist_lock_get_filter_mask() & lockFilter) == 0;
}
