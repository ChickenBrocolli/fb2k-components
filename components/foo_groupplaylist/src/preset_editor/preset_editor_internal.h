#pragma once

#include <optional>
#include <string>
#include <vector>

#include <helpers/DarkMode.h>

#include "controls/ui_kit.h"
#include "language/field_names.h"
#include "preset_editor/chip_parts.h"
#include "preset_editor/preset_lines.h"
#include "preset_editor/preset_preview.h"
#include "preset_editor/sample_albums.h"

// Shared by the parts of the preset editor: the window (preset_editor.cpp), its preview pane on the left
// (preset_editor_preview.h), its edit pane on the right (preset_editor_edit.h) and "Sort order" on top
// (preset_editor_sort.h).

// The three parts of a preset, each with its colour; and the sort order, on the top bar, in grey.
enum class EditorPart { Header, Cover, Label, Sort };

inline EditorPart PartOfKind(PresetLineKind kind) {
	switch (kind) {
	case PresetLineKind::Header:
	case PresetLineKind::HeaderEnd: return EditorPart::Header;
	case PresetLineKind::Label:
	case PresetLineKind::LabelEnd: return EditorPart::Label;
	case PresetLineKind::Sort: return EditorPart::Sort;
	default: return EditorPart::Cover;
	}
}

inline COLORREF PartColor(const UiPalette& palette, EditorPart part) {
	switch (part) {
	case EditorPart::Header: return palette.header;
	case EditorPart::Cover: return palette.cover;
	case EditorPart::Label: return palette.label;
	default: return palette.chipSelected;
	}
}

struct EditorState {
	// The name, sort pattern, cover display and label setting. The patterns are in lines.
	GroupPreset preset;
	std::vector<PresetLine> lines;
	// Per line: edited as its pattern rather than as chips.
	std::vector<bool> code;
	// The cover picture's tick. With the text lines' ticks it makes preset.coverDisplay (UpdateCoverDisplay).
	bool imageShown = true;
	CoverBreaks coverBreaks = CoverBreaks::Plain;
	// The part picked, whose lines the Visual view lists.
	EditorPart part = EditorPart::Header;
	// The one line that is open: in part, or the sort line in the editor under "Sort order"; SIZE_MAX for none.
	size_t line = 0;
	std::optional<size_t> chip;
	// The Cover part's Image row is selected, as a line would be open (line is SIZE_MAX): every cover in the preview is
	// framed. Visual view only.
	bool imageRowPicked = false;
	// Set by a click on the preview or by chips put in a line: the right pane brings the open line, or the Image row, into
	// view when it lays out.
	bool showSelection = false;

	// The tracks of the playlist around its focus, and whether the preview shows the sample albums instead.
	PreviewTracks playlistTracks;
	bool showSamples = false;
	PreviewData preview;
	// Whether the playlist shows a label row with the preset, asked while the Labels row part is picked and the preview
	// shows none; nothing while it is being looked for (LabelRowScan).
	std::optional<bool> labelRowsInPlaylist;

	GroupPreset Edited() const { return PresetWithLines(preset, lines, coverBreaks); }
	const PreviewTracks& PreviewSource() const { return showSamples ? SampleAlbumTracks() : playlistTracks; }
	void UpdateCoverDisplay() { preset.coverDisplay = CoverDisplayOfTicks(imageShown, lines); }
	bool LineInCode(size_t index) const { return index < code.size() && code[index]; }
	bool InCode() const { return LineInCode(line); }
};

// The editor window, for its panes.
class EditorHost {
public:
	virtual EditorState& State() = 0;
	virtual const UiPalette& Palette() = 0;
	virtual const UiFonts& Fonts() = 0;
	// Whether the right pane shows the Code view.
	virtual bool CodeView() = 0;
	// A setting, a line or a line's chips changed in one go: the preview is made again, and both panes lay out again.
	virtual void PresetChanged() = 0;
	// The same for a letter typed: the preview is made again once the typing pauses.
	virtual void PresetTyped() = 0;
	// The open part, line or chip changed: both panes lay out again.
	virtual void SelectionChanged() = 0;
	// The window's dark mode hooks, for the controls a pane makes: an edit box made after the window opened, the link.
	virtual fb2k::CDarkModeHooks& DarkHooks() = 0;
	// The windows that lie over the panes while open (the editor under "Sort order", a chip's popup), on the screen, for
	// their shadows.
	virtual std::vector<CRect> FloatingWindows() = 0;
	// Closes the editor under "Sort order" when the cursor goes to a line of the right pane (Tab), so it never shows
	// another line. False when it was not open.
	virtual bool CloseSortEditor() = 0;

protected:
	~EditorHost() = default;
};

// "3 lines" or "3줄". korean: the counter after the number, "개" when empty.
std::string CountText(size_t count, const char* one, const char* many, const char* korean);

// What a line shows, in words: its fields by name, with its text and separators, such as "Album artist - Album" or
// "Disc Disc number". Two fields with nothing between them are set apart with " · ": "File path · Album".
std::string LineDescription(const std::string& pattern);
// The same in pieces: everything but the field names (text around them, separators) is muted.
std::vector<std::pair<std::string, bool>> LineDescriptionParts(const std::string& pattern);

// Opens a line: its part (the sort line keeps the part), and no chip selected.
void OpenLine(EditorState& state, size_t line);
// Selects the Image row of the Cover part: no line open.
void PickImageRow(EditorState& state);
// Shows a part's lines with none of them open.
void ShowPart(EditorState& state, EditorPart part);
// Opens a part at its first line; the cover at its first text line, or its unit when it has none. Without lines, as
// ShowPart.
void OpenPart(EditorState& state, EditorPart part);
