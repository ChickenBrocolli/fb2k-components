#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "common/tab_lines.h"
#include "groups/header_line_style.h"

// Standard library only, so the unit tests build without the foobar2000 SDK.

// The preset that suits a playlist sorted by play count or date, where nearly every track starts a group.
constexpr char kArtistCoverPresetName[] = "Artist / Cover";

// What a cover block shows: the picture, the picture with text beside it, or the text alone.
// Nothing: no cover place at all, only the headers and labels (the editor's picture and text lines all unticked).
enum class CoverDisplay { Image, ImageAndText, Text, Nothing };

inline bool ShowsCoverText(CoverDisplay display) { return display == CoverDisplay::ImageAndText || display == CoverDisplay::Text; }
inline bool ShowsCoverImage(CoverDisplay display) { return display == CoverDisplay::Image || display == CoverDisplay::ImageAndText; }

// What the right end of a header line or of a label row shows: a pattern formatted for the first track of the header's
// group or the label's section, with the fields of the whole group (group_values.h) for those tracks. Each line has its
// own and draws it on its own row.
constexpr char kDefaultRightEndPattern[] = "%gp_tracks%[ \xC2\xB7 %gp_length%]";

struct RightEnd {
	std::string pattern = kDefaultRightEndPattern;
	bool shown = true;
	bool operator==(const RightEnd&) const = default;
};

// The right end of a line that shows none until the user gives it one, such as a line added in the editor
// (NewPresetLine).
inline RightEnd EmptyRightEnd() { return { "", false }; }

// Whether a line keeps room for its right end: one switched off or empty leaves the line as if it had none.
inline bool ShowsRightEnd(const RightEnd& end) { return end.shown && !end.pattern.empty(); }

// A label level: the text of its rows, such as "Disc 2", and the right end of those rows.
struct LabelLine {
	std::string pattern;
	RightEnd end;
	bool operator==(const LabelLine&) const = default;
};

// A line of the cover text beyond its pattern: the name shown before its value, and whether it shows. A hidden line
// stays in the cover text but neither shows nor splits a cover. The name is kept as CoverLineName (cover_lines.h) reads it.
// joined: the piece continues the line of the piece before it, whose name and tick are the line's (coverLinesMarked).
struct CoverLineInfo {
	std::string name;
	bool shown = true;
	bool joined = false;
	bool operator==(const CoverLineInfo&) const = default;
};

struct HeaderLine {
	std::string pattern;
	HeaderLineStyle style;
	RightEnd end;
	bool operator==(const HeaderLine&) const = default;
};

// One way to group a playlist, picked from the Groups menu.
//
// headerLines      The header lines of a group, top to bottom. Tracks with the same values share a header. Never empty.
// coverKeyPattern  Inside a header, tracks with the same value share one cover. May be empty.
// coverPattern     The text beside the cover, one line per '|'. The lines that show split the covers too (group_keys.h),
//                  but for those listed.
// coverLines       Per piece between the '|' of the cover text, the name of its line and whether it shows. A piece
//                  past its end has no name and shows; the list never ends with such a piece (TrimCoverLines).
// sortPattern      The order of "Sort playlist by this preset" and of a click on the cover column header.
// labelLines       Label rows inside a cover block, such as "Disc 2", outermost level first.
struct GroupPreset {
	std::string name;
	std::string sortPattern;
	std::vector<HeaderLine> headerLines;
	std::string coverKeyPattern;
	std::string coverPattern;
	CoverDisplay coverDisplay;
	std::vector<LabelLine> labelLines;
	// Hides a label level whose text is the same for the whole group, such as Disc 1 on a one-disc album.
	bool hideUniformLabels = true;
	// The cover text lines that list the values of their cover's tracks instead of splitting the cover where a value
	// changes, each as written in the cover text.
	std::vector<std::string> listedLines;
	std::vector<CoverLineInfo> coverLines;
	// Whether coverLines says which pieces of the cover text are one line (CoverLineInfo::joined): each line is then
	// what the user wrote, a '|' of its own included. Without it the cover text alone says what its lines are
	// (SplitCoverText).
	bool coverLinesMarked = false;
	// Every part the same, the name and the sort order too: whether the preset editor has changes (Esc keeps the window).
	bool operator==(const GroupPreset&) const = default;
};

// Drops the lines at the end that have no name and show, so a preset with the same lines is the same preset.
inline void TrimCoverLines(std::vector<CoverLineInfo>& lines) {
	while (!lines.empty() && lines.back() == CoverLineInfo{}) lines.pop_back();
}

inline CoverLineInfo CoverLineAt(const GroupPreset& preset, size_t index) {
	return index < preset.coverLines.size() ? preset.coverLines[index] : CoverLineInfo{};
}

inline std::vector<std::string> HeaderPatterns(const GroupPreset& preset) {
	std::vector<std::string> patterns;
	for (const HeaderLine& line : preset.headerLines) patterns.push_back(line.pattern);
	return patterns;
}

inline std::vector<std::string> LabelPatterns(const GroupPreset& preset) {
	std::vector<std::string> patterns;
	for (const LabelLine& line : preset.labelLines) patterns.push_back(line.pattern);
	return patterns;
}

// What a new installation starts with. The Groups preferences page edits the list.
// "Artist / Cover / Album" keeps every label: its album name is a label, which must show for an artist's only album.
// The presets headed by the artist come first, then those headed by the album; each part runs from the most
// detailed to the plainest. In the names "/" is one level down, "-" shares a line and "+" sits beside.
// "@date" and the like name a cover text line after an info item, in the UI language (ReadCoverLineName).
inline std::vector<GroupPreset> DefaultGroupPresets() {
	constexpr char albumInfo[] = "[%artist%]|[%date%]|[%codec%]|[%bitrate%]kbps|[%samplerate%]Hz|[%comment%]";
	const std::vector<CoverLineInfo> albumInfoNames = { {}, { "@date" }, { "@codec" }, { "@bitrate" }, { "@samplerate" } };
	std::vector<GroupPreset> presets = {
		{ "Artist / Cover / Album", "%path_sort%",
		  { { "[%album artist%]" } },"[%album%]", "[%album%]", CoverDisplay::Image, { { "['['%date%']' ][%album%]" }, { "[Disc %discnumber%]" } }, false },
		{ "Artist / Cover + Album Info", "%path_sort%",
		  { { "[%album artist%]" } },"[%album%]", "[%album%|][%date%|][%genre%]", CoverDisplay::ImageAndText, { { "[Disc %discnumber%]" } } },
		{ "Artist - Album / Cover", "%path_sort%",
		  { { "[%album artist% - ]['['%date%']' ][%album%]" } },"[%album%]", "[%album%]", CoverDisplay::Image, { { "[Disc %discnumber%]" } } },
		{ kArtistCoverPresetName, "%path_sort%",
		  { { "[%album artist%]" } },"[%album%]", "[%album%]", CoverDisplay::Image, {} },
		{ "Album / Disc", "%path_sort%",
		  { { "[%album%]" } },"[%album%]", albumInfo, CoverDisplay::ImageAndText, { { "[Disc %discnumber%]" } } },
		{ "Album", "%path_sort%",
		  { { "[%album%]" } },"[%album%]", albumInfo, CoverDisplay::ImageAndText, {} },
	};
	for (GroupPreset& preset : presets) {
		if (preset.coverPattern == albumInfo) preset.coverLines = albumInfoNames;
	}
	return presets;
}

// What "Add new" starts from, the plainest preset that groups at all: one header and one cover per album, no labels.
inline GroupPreset PlainGroupPreset() {
	return { "", "%path_sort%", { { "[%album%]" } },"[%album%]", "[%album%]", CoverDisplay::Image, {} };
}

constexpr char kDefaultGroupPresetName[] = "Album";

// Stored in a playlist property in place of a preset name, for "None". No preset may have this name.
constexpr char kUngroupedPresetMark[] = "\x01";

// The bits of the flags field of a saved preset. The numbers are saved, so they never change; 1 and 2 mean the same in
// the lists of 0.12 and before (preset_migration.h). 4 and 16 are retired: saved lists may hold them, so they are
// ignored and never used again.
enum PresetFlag : int {
	kPresetCoverText = 1,
	kPresetHideUniformLabels = 2,
	kPresetCoverImageHidden = 8,
	// The line holds one right end for the header, one for every label level, and the listed lines. An older form, only
	// read.
	kPresetRightEnds = 32,
	// The line holds a style per header line. Set only when a header line is not plain, so a version without styles still
	// reads a preset with plain lines.
	kPresetHeaderStyles = 64,
	// The line holds the name and the tick of each cover text line. Set only when GroupPreset::coverLines is not empty, for
	// the same reason as kPresetHeaderStyles.
	kPresetCoverLines = 128,
	// The line holds one right end for the header and the listed lines, and each label with its own right end. An older
	// form, only read.
	kPresetLabelEnds = 256,
	// The cover lines say which pieces of the cover text are one line (GroupPreset::coverLinesMarked). Set only when the
	// cover text alone would read as other lines.
	kPresetCoverLinesMarked = 512,
	// The line holds the right end of each header line and the listed lines, and each label with its own right end. The
	// form written now (SerializePresets).
	kPresetLineEnds = 1024,
};

// Whether two names are the same preset: ASCII letters match whatever their case. So two presets cannot differ
// only in case, and a panel saved with another spelling still finds its preset.
inline bool SamePresetName(const std::string& a, const std::string& b) {
	const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
	if (a.size() != b.size()) return false;
	for (size_t index = 0; index < a.size(); ++index) {
		if (lower(a[index]) != lower(b[index])) return false;
	}
	return true;
}

// The name a preset has after the renames, old name to new name: its own when it is not among them. Each name is changed
// once, so two presets can swap theirs.
inline std::string PresetNameNow(const std::string& name, const std::vector<std::pair<std::string, std::string>>& renames) {
	for (const auto& [from, to] : renames) {
		if (SamePresetName(name, from)) return to;
	}
	return name;
}

// A list of texts for each preset, by preset name. 0.12 and before saved two of these (preset_lists.h): the info lines
// picked beside the cover, and the label patterns whose right end was hidden.
using PresetLists = std::vector<std::pair<std::string, std::vector<std::string>>>;

inline std::optional<std::vector<std::string>> ListOfPreset(const PresetLists& lists, const std::string& presetName) {
	for (const auto& entry : lists) {
		if (SamePresetName(entry.first, presetName)) return entry.second;
	}
	return std::nullopt;
}

// How the right ends show in a preset saved in an older form, before each line had its own.
// header and labels: whether the header's and the labels' show, for a preset saved without right ends. They come from
// ViewSettings::showTrackSummary and trackSummaryPlace (OldRightEndsOf).
// hiddenLabels: the label patterns of each preset whose rows show none.
struct OldRightEnds {
	bool header = true;
	bool labels = true;
	PresetLists hiddenLabels;
};

// For a preset saved with one right end for its header: the first header line takes it, the others get none.
inline void GiveHeaderOldRightEnd(GroupPreset& preset, const RightEnd& only) {
	for (size_t line = 0; line < preset.headerLines.size(); ++line) preset.headerLines[line].end = line == 0 ? only : EmptyRightEnd();
}

// For a preset saved with one right end for its labels (shared): every label line takes it, off on the levels old hides.
inline void GiveLabelsOldRightEnd(GroupPreset& preset, const RightEnd& shared, const OldRightEnds& old) {
	const std::vector<std::string> hidden = ListOfPreset(old.hiddenLabels, preset.name).value_or(std::vector<std::string>());
	for (LabelLine& line : preset.labelLines) {
		line.end = shared;
		if (std::find(hidden.begin(), hidden.end(), line.pattern) != hidden.end()) line.end.shown = false;
	}
}

// The shipped presets with their right ends shown as old says, for a profile that never saved a preset list: its old
// settings still count, once (ReadSavedPresets).
inline std::vector<GroupPreset> DefaultGroupPresets(const OldRightEnds& old) {
	std::vector<GroupPreset> presets = DefaultGroupPresets();
	for (GroupPreset& preset : presets) {
		GiveHeaderOldRightEnd(preset, { kDefaultRightEndPattern, old.header });
		GiveLabelsOldRightEnd(preset, { kDefaultRightEndPattern, old.labels }, old);
	}
	return presets;
}

inline int CoverDisplayFlags(CoverDisplay display) {
	return (ShowsCoverText(display) ? kPresetCoverText : 0) | (ShowsCoverImage(display) ? 0 : kPresetCoverImageHidden);
}

// A hidden picture without the text flag shows no cover place.
inline CoverDisplay CoverDisplayOfFlags(int flags) {
	if ((flags & kPresetCoverImageHidden) != 0) return (flags & kPresetCoverText) != 0 ? CoverDisplay::Text : CoverDisplay::Nothing;
	return (flags & kPresetCoverText) != 0 ? CoverDisplay::ImageAndText : CoverDisplay::Image;
}

// The fields of a saved preset line and the flags it sets, as SerializePresets writes them, for the settings file to say
// above its preset lines. It changes with SerializePresets and PresetFlag.
constexpr char kPresetLineFields[] = "name, sort, flags (1 cover text, 2 hide uniform labels, 8 no cover image, 64 header line "
	"styles saved, 128 cover line names saved, 512 cover lines marked, 1024 right ends saved), cover key, cover text, number "
	"of header lines, header lines, for each header line its right end and 1 if shown, number of listed cover lines, listed "
	"cover lines, with flag 64 the style of each header line, with flag 128 the number of cover lines and for each its name "
	"and 1 if shown (2 if it continues the line before it, with flag 512), then for each label its pattern, its right end "
	"and 1 if shown";

// Text form of a preset list (tab_lines.h). The fields are name, sort pattern, the flags (PresetFlag), cover key
// pattern, cover text pattern, the number of header lines, the header lines; then the right end of each header line
// (pattern, and 1 or 0 for shown), the number of listed lines and the listed lines; with kPresetHeaderStyles, the style of
// each header line (StyleText); with kPresetCoverLines, the number of cover lines and each one's name and 1 or 0 for
// shown, or 2 for one that continues the line before it; then per label its pattern and its right end, as a header line's.
inline std::string SerializePresets(const std::vector<GroupPreset>& presets) {
	std::string out;
	for (const GroupPreset& preset : presets) {
		const bool styled = std::any_of(preset.headerLines.begin(), preset.headerLines.end(), [](const HeaderLine& line) { return !line.style.IsPlain(); });
		const int flags = CoverDisplayFlags(preset.coverDisplay) | (preset.hideUniformLabels ? kPresetHideUniformLabels : 0)
			| kPresetLineEnds | (styled ? kPresetHeaderStyles : 0) | (preset.coverLines.empty() ? 0 : kPresetCoverLines)
			| (preset.coverLinesMarked ? kPresetCoverLinesMarked : 0);
		std::vector<std::string> fields = { preset.name, preset.sortPattern, std::to_string(flags), preset.coverKeyPattern,
			preset.coverPattern, std::to_string(preset.headerLines.size()) };
		const auto addEnd = [&fields](const RightEnd& end) {
			fields.push_back(end.pattern);
			fields.push_back(end.shown ? "1" : "0");
		};
		for (const HeaderLine& line : preset.headerLines) fields.push_back(line.pattern);
		for (const HeaderLine& line : preset.headerLines) addEnd(line.end);
		fields.push_back(std::to_string(preset.listedLines.size()));
		fields.insert(fields.end(), preset.listedLines.begin(), preset.listedLines.end());
		if (styled) {
			for (const HeaderLine& line : preset.headerLines) fields.push_back(StyleText(line.style));
		}
		if (!preset.coverLines.empty()) {
			fields.push_back(std::to_string(preset.coverLines.size()));
			for (const CoverLineInfo& line : preset.coverLines) {
				fields.push_back(line.name);
				fields.push_back(line.joined ? "2" : line.shown ? "1" : "0");
			}
		}
		for (const LabelLine& line : preset.labelLines) {
			fields.push_back(line.pattern);
			addEnd(line.end);
		}
		out += JoinFieldLine(fields);
	}
	return out;
}

// Reads every form SerializePresets has written; old says how the right ends show in the older ones (OldRightEnds). A
// preset saved without right ends takes the default ones.
// A line with fewer than six fields, fewer header lines, right ends or listed lines than it counts, labels that are not
// each three fields, an empty name or the name kUngroupedPresetMark is skipped. A preset saved without a header line gets
// an empty one. With no styles, or too few fields for them, the header lines are plain; so with the cover lines, which
// then have no names and show.
inline std::vector<GroupPreset> ParsePresets(const std::string& text, const OldRightEnds& old = {}) {
	constexpr size_t fixedFields = 6;
	std::vector<GroupPreset> presets;
	for (const std::vector<std::string>& fields : SplitFieldLines(text)) {
		if (fields.size() < fixedFields || fields[0].empty() || fields[0] == kUngroupedPresetMark) continue;
		const int flags = std::atoi(fields[2].c_str());
		const long headerCount = std::atol(fields[5].c_str());
		if (headerCount < 0 || static_cast<size_t>(headerCount) > fields.size() - fixedFields) continue;
		size_t at = fixedFields + static_cast<size_t>(headerCount);
		GroupPreset preset{ fields[0], fields[1], {}, fields[3], fields[4], CoverDisplayOfFlags(flags), {},
			(flags & kPresetHideUniformLabels) != 0 };
		for (size_t index = fixedFields; index < at; ++index) preset.headerLines.push_back({ fields[index] });
		const auto readEnd = [&fields, &at] {
			at += 2;
			return RightEnd{ fields[at - 2], fields[at - 1] != "0" };
		};
		const bool lineEnds = (flags & kPresetLineEnds) != 0;
		const bool labelEnds = lineEnds || (flags & kPresetLabelEnds) != 0;
		RightEnd headerEnd{ kDefaultRightEndPattern, old.header };
		RightEnd labelsEnd{ kDefaultRightEndPattern, old.labels };
		if (labelEnds || (flags & kPresetRightEnds) != 0) {
			// A right end for each header line, or one for the header; one for the labels, unless each has its own; and the
			// count of listed lines.
			const size_t ends = (lineEnds ? preset.headerLines.size() : 1) + (labelEnds ? 0 : 1);
			if (fields.size() - at < 2 * ends + 1) continue;
			if (lineEnds) {
				for (HeaderLine& line : preset.headerLines) line.end = readEnd();
			} else {
				headerEnd = readEnd();
			}
			if (!labelEnds) labelsEnd = readEnd();
			const long listedCount = std::atol(fields[at++].c_str());
			if (listedCount < 0 || static_cast<size_t>(listedCount) > fields.size() - at) continue;
			preset.listedLines.assign(fields.begin() + static_cast<std::ptrdiff_t>(at), fields.begin() + static_cast<std::ptrdiff_t>(at) + listedCount);
			at += static_cast<size_t>(listedCount);
		}
		if ((flags & kPresetHeaderStyles) != 0 && fields.size() - at >= preset.headerLines.size()) {
			for (HeaderLine& line : preset.headerLines) line.style = StyleOfText(fields[at++]);
		}
		if ((flags & kPresetCoverLines) != 0 && at < fields.size()) {
			const long count = std::atol(fields[at].c_str());
			if (count >= 0 && static_cast<size_t>(count) <= (fields.size() - at - 1) / 2) {
				++at;
				preset.coverLinesMarked = (flags & kPresetCoverLinesMarked) != 0;
				for (long index = 0; index < count; ++index, at += 2) {
					preset.coverLines.push_back({ fields[at], fields[at + 1] != "0", preset.coverLinesMarked && fields[at + 1] == "2" });
				}
				TrimCoverLines(preset.coverLines);
			}
		} else {
			preset.coverLinesMarked = (flags & kPresetCoverLinesMarked) != 0;
		}
		if (preset.headerLines.empty()) preset.headerLines.emplace_back();
		if (!lineEnds) GiveHeaderOldRightEnd(preset, headerEnd);
		if (labelEnds) {
			if ((fields.size() - at) % 3 != 0) continue;
			while (at < fields.size()) {
				preset.labelLines.push_back({ fields[at++] });
				preset.labelLines.back().end = readEnd();
			}
		} else {
			for (; at < fields.size(); ++at) preset.labelLines.push_back({ fields[at] });
			GiveLabelsOldRightEnd(preset, labelsEnd, old);
		}
		presets.push_back(std::move(preset));
	}
	return presets;
}

// Shipped presets that were renamed: old name, new name.
constexpr std::pair<const char*, const char*> kRenamedPresets[] = {
	{ "Album + Disc", "Album / Disc" },
};

inline std::optional<size_t> FindPresetByExactName(const std::vector<GroupPreset>& presets, const std::string& name) {
	for (size_t index = 0; index < presets.size(); ++index) {
		if (SamePresetName(presets[index].name, name)) return index;
	}
	return std::nullopt;
}

// A shipped preset that was renamed is still found by its old name, unless a preset has that name.
inline std::optional<size_t> FindPresetByName(const std::vector<GroupPreset>& presets, const std::string& name) {
	if (const auto found = FindPresetByExactName(presets, name)) return found;
	for (const auto& [oldName, newName] : kRenamedPresets) {
		if (SamePresetName(name, oldName)) return FindPresetByExactName(presets, newName);
	}
	return std::nullopt;
}

// Where the preset of this name is in a changed list: under its new name when it was renamed, and the first preset when
// it is gone. renames pairs an old name with its new name.
inline size_t PresetIndexNow(const std::vector<GroupPreset>& presets, const std::string& name, const std::vector<std::pair<std::string, std::string>>& renames) {
	return FindPresetByName(presets, PresetNameNow(name, renames)).value_or(0);
}

enum class PresetNameProblem { None, Empty, Duplicate };

struct PresetNameCheck {
	PresetNameProblem problem = PresetNameProblem::None;
	size_t index = 0;
};

// Every preset needs a name that no other preset has. Reports the first problem, with the index of the preset that has it.
inline PresetNameCheck CheckPresetNames(const std::vector<GroupPreset>& presets) {
	for (size_t index = 0; index < presets.size(); ++index) {
		const std::string& name = presets[index].name;
		if (name.find_first_not_of(' ') == std::string::npos || name == kUngroupedPresetMark) {
			return { PresetNameProblem::Empty, index };
		}
		for (size_t earlier = 0; earlier < index; ++earlier) {
			if (SamePresetName(presets[earlier].name, name)) return { PresetNameProblem::Duplicate, index };
		}
	}
	return {};
}
