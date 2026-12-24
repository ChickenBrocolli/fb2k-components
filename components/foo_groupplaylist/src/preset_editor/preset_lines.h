#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "groups/group_preset.h"
#include "groups/group_values.h"
#include "groups/cover_lines.h"
#include "groups/info_lines.h"

// The patterns of a preset as the lines of the preset editor, in this order: the header lines, each followed by its right
// end; the cover key, which decides which tracks share a cover; the info lines beside the cover (the lines of the cover
// text, as the panel reads them); the label lines, each followed by its right end; the sort pattern. A hidden info line
// stays in the cover text but neither shows nor splits a cover (GroupPreset::coverLines).
// Standard library only, so the unit tests build without the foobar2000 SDK.

// HeaderEnd, LabelEnd: the right end of a header line (HeaderLine::end) or a label line (LabelLine::end). It always follows
// its line and is edited in that line's row (RightEndOf). CoverText: an info line. The order is that of the lines
// (PlaceForNewLine).
enum class PresetLineKind { Header, HeaderEnd, CoverKey, CoverText, Label, LabelEnd, Sort };

inline bool IsRightEnd(PresetLineKind kind) {
	return kind == PresetLineKind::HeaderEnd || kind == PresetLineKind::LabelEnd;
}

// The kind of the right end that a line of this kind has, nothing for a kind without one.
inline std::optional<PresetLineKind> RightEndKindOf(PresetLineKind kind) {
	if (kind == PresetLineKind::Header) return PresetLineKind::HeaderEnd;
	if (kind == PresetLineKind::Label) return PresetLineKind::LabelEnd;
	return std::nullopt;
}

struct PresetLine {
	PresetLineKind kind = PresetLineKind::Header;
	std::string pattern;
	// Info lines and right ends only.
	bool shown = true;
	// Info lines only: the name shown before the value, as kept (CoverLineInfo::name, ReadCoverLineName).
	std::string name;
	// Info lines only: the line lists the values of its cover's tracks instead of splitting the cover where one changes
	// (GroupPreset::listedLines).
	bool lists = false;
	// Header lines only (HeaderLine::style).
	HeaderLineStyle style;
};

// The right end of the line at index, right after it. SIZE_MAX for a line without one.
inline size_t RightEndOf(const std::vector<PresetLine>& lines, size_t index) {
	const size_t end = index + 1;
	return index < lines.size() && end < lines.size() && RightEndKindOf(lines[index].kind) == lines[end].kind ? end : SIZE_MAX;
}

// How many lines the line at index takes along when it is added, removed or moved: its right end too.
inline size_t LinesMovedWith(const std::vector<PresetLine>& lines, size_t index) {
	if (index >= lines.size()) return 0;
	return RightEndOf(lines, index) == SIZE_MAX ? 1 : 2;
}

inline bool IsListed(const GroupPreset& preset, const std::string& entry) {
	return std::find(preset.listedLines.begin(), preset.listedLines.end(), entry) != preset.listedLines.end();
}

// The lines of the cover text that an info line makes. A | between patterns that each stand alone ("%genre%|%codec%")
// breaks the line in two, on screen and when the preset opens again. Any other |, such as one in the text of a function,
// is part of the line.
inline std::vector<std::string> CoverLinesOfLine(const PresetLine& line) {
	std::vector<std::string> pieces = PatternLines(line.pattern);
	for (const std::string& piece : pieces) {
		if (WholePatternOf(piece) != piece) return { line.pattern };
	}
	return pieces;
}

// The info lines of a preset. A cover text that cannot be cut into lines that stand alone, and marks none, is one line
// here, with the name of its first piece, shown while any piece shows and listing while any does.
inline std::vector<PresetLine> InfoLinesOfPreset(const GroupPreset& preset) {
	const PresetCoverText cover = ReadCoverText(preset);
	std::vector<PresetLine> lines;
	for (size_t index = 0; index < cover.lines.size(); ++index) {
		const CoverLineInfo info = CoverLineAt(preset, cover.firstPieces[index]);
		if (cover.cut || index == 0) {
			lines.push_back({ PresetLineKind::CoverText, cover.cut ? cover.lines[index] : preset.coverPattern, info.shown, info.name });
		}
		lines.back().shown = lines.back().shown || info.shown;
		lines.back().lists = lines.back().lists || IsListed(preset, cover.lines[index]);
	}
	return lines;
}

// breaks, when given, is set to how the cover text joins its lines, for PresetWithLines.
inline std::vector<PresetLine> LinesOfPreset(const GroupPreset& preset, CoverBreaks* breaks = nullptr) {
	std::vector<PresetLine> lines;
	const auto addWithEnd = [&lines](PresetLine line, const RightEnd& end) {
		const PresetLineKind endKind = *RightEndKindOf(line.kind);
		lines.push_back(std::move(line));
		lines.push_back({ endKind, end.pattern, end.shown });
	};
	for (const HeaderLine& header : preset.headerLines) {
		PresetLine line{ PresetLineKind::Header, header.pattern };
		line.style = header.style;
		addWithEnd(std::move(line), header.end);
	}
	if (lines.empty()) addWithEnd({ PresetLineKind::Header, "" }, RightEnd{});
	lines.push_back({ PresetLineKind::CoverKey, preset.coverKeyPattern });
	if (breaks) *breaks = ReadCoverText(preset).breaks;
	for (PresetLine& line : InfoLinesOfPreset(preset)) lines.push_back(std::move(line));
	for (const LabelLine& label : preset.labelLines) addWithEnd({ PresetLineKind::Label, label.pattern }, label.end);
	lines.push_back({ PresetLineKind::Sort, preset.sortPattern });
	return lines;
}

// Sets the cover text and what the preset keeps of its lines (coverPattern, coverLines, listedLines) from the info lines,
// the empty ones too.
// - A line that makes several (CoverLinesOfLine) gives its name to the first, and its tick and its listing to each.
// - Where the text alone would not read back as these lines, they are marked (GroupPreset::coverLinesMarked).
// - With no info line ticked the cover display shows no text (CoverDisplayOfTicks), so the lines are kept as shown, to
//   show again as they were once the text does. A listing line is listed whether it shows or not, for the same reason.
// - A text that could not be cut opened as one line (InfoLinesOfPreset). While that line's pattern stays, its rows show only
//   when the text is formatted as a whole, so nothing is marked. The line cannot show what the preset keeps of each row, so
//   its tick and its listing go to every row only once the user changes them; its name is the first row's.
inline void SetCoverText(GroupPreset& preset, const std::vector<PresetLine>& lines, CoverBreaks breaks) {
	const GroupPreset before = preset;
	std::optional<PresetLine> uncut;
	if (!ReadCoverText(before).cut) uncut = InfoLinesOfPreset(before).front();
	const auto isUncut = [&uncut](const PresetLine& line) { return uncut && line.kind == PresetLineKind::CoverText && line.pattern == uncut->pattern; };
	const bool keepsUncut = std::any_of(lines.begin(), lines.end(), isUncut);
	const bool anyShown = std::any_of(lines.begin(), lines.end(), [](const PresetLine& line) { return line.kind == PresetLineKind::CoverText && line.shown; });
	std::vector<std::string> coverLines;
	std::vector<CoverLineInfo> infos;
	preset.listedLines.clear();
	for (const PresetLine& line : lines) {
		if (line.kind != PresetLineKind::CoverText) continue;
		const bool rowsStay = isUncut(line);
		const std::vector<std::string> rows = keepsUncut ? PatternLines(line.pattern) : CoverLinesOfLine(line);
		for (size_t row = 0; row < rows.size(); ++row) {
			CoverLineInfo info = rowsStay ? CoverLineAt(before, row) : CoverLineInfo{};
			if (row == 0) info.name = line.name;
			if (anyShown && !(rowsStay && line.shown && uncut->shown)) info.shown = line.shown;
			infos.push_back(std::move(info));
			const bool lists = rowsStay && line.lists == uncut->lists ? IsListed(before, rows[row]) : line.lists;
			if (lists && !IsListed(preset, rows[row])) preset.listedLines.push_back(rows[row]);
			coverLines.push_back(rows[row]);
		}
	}
	preset.coverPattern = JoinCoverText(coverLines, breaks);
	preset.coverLinesMarked = false;
	const PresetCoverText unmarked = ReadCoverText(preset);
	preset.coverLinesMarked = !keepsUncut && !preset.coverPattern.empty() && (!unmarked.cut || unmarked.lines != coverLines);
	if (!preset.coverLinesMarked) {
		preset.coverLines = std::move(infos);
	} else {
		preset.coverPattern = JoinCoverText(coverLines, CoverBreaks::Plain);
		preset.coverLines.clear();
		for (size_t index = 0; index < coverLines.size(); ++index) {
			preset.coverLines.push_back(std::move(infos[index]));
			for (size_t piece = 1; piece < PatternLines(coverLines[index]).size(); ++piece) preset.coverLines.push_back({ "", true, true });
		}
	}
	TrimCoverLines(preset.coverLines);
}

// The preset with these lines. Empty header and label lines are left out with their right ends, but a preset keeps one
// header line: with none left, the first one's right end on a line without text.
inline GroupPreset PresetWithLines(GroupPreset preset, const std::vector<PresetLine>& lines, CoverBreaks breaks = CoverBreaks::Plain) {
	preset.headerLines.clear();
	preset.labelLines.clear();
	SetCoverText(preset, lines, breaks);
	const auto endOf = [&lines](size_t index) {
		const size_t end = RightEndOf(lines, index);
		return end == SIZE_MAX ? RightEnd{} : RightEnd{ lines[end].pattern, lines[end].shown };
	};
	for (size_t index = 0; index < lines.size(); ++index) {
		const PresetLine& line = lines[index];
		switch (line.kind) {
		case PresetLineKind::Header:
			if (!line.pattern.empty()) preset.headerLines.push_back({ line.pattern, line.style, endOf(index) });
			break;
		case PresetLineKind::CoverKey: preset.coverKeyPattern = line.pattern; break;
		case PresetLineKind::CoverText: break;
		case PresetLineKind::Label:
			if (!line.pattern.empty()) preset.labelLines.push_back({ line.pattern, endOf(index) });
			break;
		case PresetLineKind::HeaderEnd:
		case PresetLineKind::LabelEnd: break;
		case PresetLineKind::Sort: preset.sortPattern = line.pattern; break;
		}
	}
	if (preset.headerLines.empty()) {
		const auto first = std::find_if(lines.begin(), lines.end(), [](const PresetLine& line) { return line.kind == PresetLineKind::Header; });
		preset.headerLines.push_back({ "", {}, endOf(static_cast<size_t>(first - lines.begin())) });
	}
	return preset;
}

// Per piece between the | of the cover text the lines make (PresetWithLines, CoverLine::source), the index of the line
// it comes from.
inline std::vector<size_t> LinesOfCoverText(const std::vector<PresetLine>& lines) {
	std::vector<size_t> sources;
	for (size_t index = 0; index < lines.size(); ++index) {
		if (lines[index].kind != PresetLineKind::CoverText) continue;
		for (size_t piece = 0; piece < PatternLines(lines[index].pattern).size(); ++piece) sources.push_back(index);
	}
	return sources;
}

// A line the user adds: empty and shown; a cover text line is named after its first field (kFirstFieldName) until the user
// changes the name. A new line's right end is empty and off (EmptyRightEnd), so it does not repeat the tracks and length
// that the lines a preset starts with already show.
inline PresetLine NewPresetLine(PresetLineKind kind) {
	if (IsRightEnd(kind)) return { kind, EmptyRightEnd().pattern, EmptyRightEnd().shown };
	return { kind, "", true, kind == PresetLineKind::CoverText ? kFirstFieldName : "" };
}

// The place of a new line of this kind: after the last line of its kind (with its right end), or where its kind starts.
inline size_t PlaceForNewLine(const std::vector<PresetLine>& lines, PresetLineKind kind) {
	const PresetLineKind last = RightEndKindOf(kind).value_or(kind);
	size_t place = 0;
	for (size_t index = 0; index < lines.size(); ++index) {
		if (static_cast<int>(lines[index].kind) <= static_cast<int>(last)) place = index + 1;
	}
	return place;
}

// The lines a new line of this kind is: the line, and its right end when its kind has one.
inline std::vector<PresetLine> NewLinesOfKind(PresetLineKind kind) {
	std::vector<PresetLine> lines = { NewPresetLine(kind) };
	if (const std::optional<PresetLineKind> end = RightEndKindOf(kind)) lines.push_back(NewPresetLine(*end));
	return lines;
}

// The line in whose row the line at index is edited: a right end's line (RightEndOf), or the line itself.
inline size_t RowOfLine(const std::vector<PresetLine>& lines, size_t index) {
	return index > 0 && index < lines.size() && IsRightEnd(lines[index].kind) ? index - 1 : index;
}

// Moves count items at from to stand before the item at before, an index as it was before the move.
template <typename Item>
void MoveItems(std::vector<Item>& items, size_t from, size_t count, size_t before) {
	if (count == 0 || from + count > items.size() || before > items.size() || (before >= from && before <= from + count)) return;
	std::vector<Item> moved(items.begin() + static_cast<std::ptrdiff_t>(from), items.begin() + static_cast<std::ptrdiff_t>(from + count));
	items.erase(items.begin() + static_cast<std::ptrdiff_t>(from), items.begin() + static_cast<std::ptrdiff_t>(from + count));
	const size_t to = before > from ? before - count : before;
	items.insert(items.begin() + static_cast<std::ptrdiff_t>(to), moved.begin(), moved.end());
}

// Whether the line at from can move to stand before the line at before: a line of its kind other than itself, or the
// place right after the last line of its kind. A right end moves only with its line.
inline bool CanMoveLine(const std::vector<PresetLine>& lines, size_t from, size_t before) {
	if (from >= lines.size() || IsRightEnd(lines[from].kind) || before == from || before == from + LinesMovedWith(lines, from)) return false;
	const PresetLineKind kind = lines[from].kind;
	return (before < lines.size() && lines[before].kind == kind) || before == PlaceForNewLine(lines, kind);
}

inline size_t CountOfKind(const std::vector<PresetLine>& lines, PresetLineKind kind) {
	size_t count = 0;
	for (const PresetLine& line : lines) count += line.kind == kind;
	return count;
}

// The cover key, the right ends and the sort line always stay, and so does the last header line. A line goes with its
// right end (LinesMovedWith).
inline bool CanRemoveLine(const std::vector<PresetLine>& lines, size_t index) {
	if (index >= lines.size() || lines[index].kind == PresetLineKind::CoverKey || lines[index].kind == PresetLineKind::Sort || IsRightEnd(lines[index].kind)) return false;
	return lines[index].kind != PresetLineKind::Header || CountOfKind(lines, PresetLineKind::Header) > 1;
}

// Which lines the Visual view edits as their pattern: those with a part that no chip can show. before: the last answer,
// nothing when the editor opens. The sort line has a button that switches it, so it stays as it was there.
inline std::vector<bool> LinesInCode(const std::vector<PresetLine>& lines, const std::vector<bool>& before = {}) {
	std::vector<bool> code;
	for (size_t index = 0; index < lines.size(); ++index) {
		const std::vector<PatternChip> chips = ChipsOfPattern(lines[index].pattern);
		const bool hasCode = std::any_of(chips.begin(), chips.end(), [](const PatternChip& chip) { return chip.kind == PatternChip::Kind::Code; });
		code.push_back(lines[index].kind == PresetLineKind::Sort && index < before.size() ? before[index] : hasCode);
	}
	return code;
}

// An info line can list its values, rather than split, when it has something that could split a cover.
inline bool CanListLine(const PresetLine& line) {
	return line.kind == PresetLineKind::CoverText && !HasNothingToSplit(line.pattern);
}

// Whether a change of the line's value splits: a header line, the cover key, and an info line that does not list.
inline bool LineSplits(const PresetLine& line) {
	return line.kind == PresetLineKind::Header || line.kind == PresetLineKind::CoverKey || (line.kind == PresetLineKind::CoverText && !line.lists);
}

// The line to open after the open line was removed from the index removed (lines no longer hold it): the line of its kind
// that moved up into its place, or the one above when it was the last. SIZE_MAX when no line of its kind is left.
inline size_t LineOpenAfterRemoving(const std::vector<PresetLine>& lines, size_t removed, PresetLineKind kind) {
	if (removed < lines.size() && lines[removed].kind == kind) return removed;
	if (removed > 0 && removed <= lines.size()) {
		const size_t above = RowOfLine(lines, removed - 1);
		if (lines[above].kind == kind) return above;
	}
	return SIZE_MAX;
}

inline bool CanHideLine(const std::vector<PresetLine>& lines, size_t index) {
	return index < lines.size() && (lines[index].kind == PresetLineKind::CoverText || IsRightEnd(lines[index].kind));
}

// True for a right end that the preset leaves out with its empty line (PresetWithLines); not the first header line's while
// no header line has anything, which the preset keeps. The editor keeps its pattern and its tick, which cannot be pressed,
// for when the line has something again.
inline bool RightEndHasNoLine(const std::vector<PresetLine>& lines, size_t index) {
	if (index == 0 || index >= lines.size() || !IsRightEnd(lines[index].kind) || !lines[index - 1].pattern.empty()) return false;
	if (lines[index].kind != PresetLineKind::HeaderEnd) return true;
	const auto isHeader = [](const PresetLine& line) { return line.kind == PresetLineKind::Header; };
	const bool anyText = std::any_of(lines.begin(), lines.end(), [&](const PresetLine& line) { return isHeader(line) && !line.pattern.empty(); });
	const size_t first = static_cast<size_t>(std::find_if(lines.begin(), lines.end(), isHeader) - lines.begin());
	return anyText || first != index - 1;
}

inline size_t ShownInfoLines(const std::vector<PresetLine>& lines) {
	size_t shown = 0;
	for (const PresetLine& line : lines) shown += line.kind == PresetLineKind::CoverText && line.shown;
	return shown;
}

inline CoverDisplay CoverDisplayOfTicks(bool imageShown, const std::vector<PresetLine>& lines) {
	const bool text = ShownInfoLines(lines) > 0;
	if (imageShown) return text ? CoverDisplay::ImageAndText : CoverDisplay::Image;
	return text ? CoverDisplay::Text : CoverDisplay::Nothing;
}

// The ticks of a saved display: a preset that shows no text has every text line unticked, so it looks the same.
inline void SetTicksOfDisplay(CoverDisplay display, std::vector<PresetLine>& lines) {
	if (ShowsCoverText(display)) return;
	for (PresetLine& line : lines) {
		if (line.kind == PresetLineKind::CoverText) line.shown = false;
	}
}

// The line's number among the lines of its kind, from 1.
inline size_t NumberAmongItsKind(const std::vector<PresetLine>& lines, size_t index) {
	size_t number = 0;
	for (size_t walk = 0; walk <= index && walk < lines.size(); ++walk) number += lines[walk].kind == lines[index].kind;
	return number;
}


