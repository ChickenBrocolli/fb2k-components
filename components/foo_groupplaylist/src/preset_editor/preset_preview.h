#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <helpers/fb2kWorkerTool.h>

#include "groups/group_model.h"
#include "preset_editor/label_scan.h"
#include "preset_editor/preset_lines.h"
#include "preset_editor/preview_track.h"

// What the preset editor's preview shows: some tracks of the active playlist, or the sample albums, grouped by the preset
// being edited the way a panel groups them (GroupModel).

struct PreviewData {
	struct Track {
		std::string number;
		std::string title;
		std::string length;
	};
	// A shown info line: the index of its line in the editor's lines (SIZE_MAX for none), its name and text, and whether
	// it is drawn paler for being the same as on the cover above (cover_line_looks.h).
	struct InfoRow {
		size_t line = 0;
		std::string label;
		std::string text;
		bool dimmed = false;
	};
	struct Block {
		// The block's first track, whose cover the panel shows.
		PreviewTrack track;
		// The info lines that take a row (CoverLine::takesRow).
		std::vector<InfoRow> rows;
		// The block starts inside its group, where the covers split.
		bool split = false;
	};
	struct Album {
		std::vector<std::string> headers;
		// Per header line, the text at its right end.
		std::vector<std::string> headerEnds;
	};
	// A header line of the preset: the index of its line in the editor's lines, and whether the preset shows its right end.
	struct HeaderRow {
		size_t line = 0;
		bool endShown = false;
	};

	std::vector<Track> tracks;
	GroupModel model;
	std::vector<Album> albums;
	std::vector<Block> blocks;
	// The rows a cover keeps for its info lines, as the panel keeps them, whether they all show or not.
	size_t infoRows = 0;
	std::vector<HeaderRow> headerLines;
	// Per label level, the index of its line in the editor's lines. The model holds the label rows and their text.
	std::vector<size_t> labelLines;
	// What shows in place of the tracks when there are none: "(the playlist is empty)".
	std::string empty;
	// Whether any of these tracks has a label row above it. Whether the rest of the playlist has one is LabelRowScan's.
	bool labelRowShown = false;
};

// Whether the playlist the editor opened on shows a label row with the preset, looked through on a worker thread so the
// window never waits for it. The tracks are taken once, with the preview's (the playlist may change meanwhile, the
// preview stays), and the answers are kept per preset (LabelScanKey) until the window closes or tags change.
class LabelRowScan : private metadb_io_callback_dynamic_impl_base {
public:
	void TakePlaylist();
	// The answer for the preset with these lines, or nothing yet: then it is looked for, and arrived is called on the
	// main thread once it is known (or tags changed), to ask again.
	std::optional<bool> Answer(const GroupPreset& preset, const std::vector<PresetLine>& lines, std::function<void()> arrived);

private:
	void on_changed_sorted(metadb_handle_list_cref items, bool fromHook) override;
	void Arrived();

	metadb_handle_list m_tracks;
	// The same tracks, sorted, to find whether changed tags are theirs.
	std::vector<const metadb_handle*> m_sortedTracks;
	bool m_tooMany = false;
	LabelScanAnswers m_answers;
	// The key being looked for, and the flag that stops that look.
	std::string m_scanning;
	std::shared_ptr<std::atomic<bool>> m_stop;
	std::function<void()> m_arrived;
	fb2k::workerTool m_worker;
};

// The tracks the preview starts with: the run of the active playlist around its focused track that shares the
// preset's group header, at most limit of them, then the tracks after it up to fill of them, so a small album shows
// with the next ones and where the header changes.
PreviewTracks PreviewTracksAroundFocus(const GroupPreset& preset, size_t limit, size_t fill);

// preset is the preset the lines make (PresetWithLines): the cover lines show as the panel will show them once saved
// (ResolveCoverLines).
PreviewData BuildPreview(const PreviewTracks& tracks, const GroupPreset& preset, const std::vector<PresetLine>& lines);
