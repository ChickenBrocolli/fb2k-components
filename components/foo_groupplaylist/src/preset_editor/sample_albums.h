#pragma once

#include "preset_editor/preview_track.h"

// The sample albums the preset editor's preview can show instead of the playlist (sample_album_list.h).
const PreviewTracks& SampleAlbumTracks();

// The cover of a sample album: colours and shapes drawn for it, a different look for each album, filling the square.
void DrawSampleCover(CDCHandle dc, size_t album, const CRect& square);
