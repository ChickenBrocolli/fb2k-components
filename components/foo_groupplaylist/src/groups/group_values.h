#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "common/short_list.h"
#include "groups/cover_lines.h"
#include "groups/group_keys.h"
#include "groups/group_model.h"
#include "groups/group_preset.h"
#include "text/field_list.h"
#include "text/pattern_chips.h"

// The values of a group of tracks, rather than of one track: GroupPlaylist's own fields (%gp_tracks% and the like), the
// values a listed cover line shows (CoverLine::splits off), and the range a bitrate shows over a cover. The panel and
// the preset editor's preview both make them here, each formatting the patterns with its own tracks.
// Standard library only, so the unit tests build without the foobar2000 SDK.
//
// Where a pattern is used decides its group: a header line and its right end take the header's tracks, a cover
// text line the cover's, a label row and its right end the label's section (GroupModel::SectionItems).
//
// While the tracks are grouped, every field of the whole group gives kGroupValuePlaceholder, so it never splits a group
// and a line holding nothing else still has a value. The lines with such a field are formatted again with the values
// once the groups are made; nothing else shows the placeholder.

enum class GroupField { Tracks, TrackCount, Length, Bitrate, Size, Playcount };

// The group fields a pattern uses, one bit per field.
using GroupFieldSet = unsigned;

inline GroupFieldSet FieldBit(GroupField field) {
	return 1u << static_cast<unsigned>(field);
}

constexpr char kGroupValuePlaceholder[] = "\x1e";

namespace group_values_detail {

inline bool IsWholeNumber(std::string_view text) {
	if (text.empty()) return false;
	for (const char c : text) {
		if (c < '0' || c > '9') return false;
	}
	return true;
}

// Whole numbers in order of size, whatever zeros lead them.
inline bool NumberLess(std::string_view a, std::string_view b) {
	const auto digits = [](std::string_view text) {
		const size_t first = text.find_first_not_of('0');
		return first == std::string_view::npos ? std::string_view() : text.substr(first);
	};
	const std::string_view x = digits(a);
	const std::string_view y = digits(b);
	return x.size() != y.size() ? x.size() < y.size() : x < y;
}

} // namespace group_values_detail

// Field names are matched whatever the case of their ASCII letters, as foobar2000 matches them.
inline std::optional<GroupField> GroupFieldOfName(std::string_view name) {
	constexpr std::pair<std::string_view, GroupField> names[] = {
		{ "gp_tracks", GroupField::Tracks },
		{ "gp_track_count", GroupField::TrackCount },
		{ "gp_length", GroupField::Length },
		{ "gp_bitrate", GroupField::Bitrate },
		{ "gp_size", GroupField::Size },
		{ "gp_playcount", GroupField::Playcount },
	};
	for (const auto& [fieldName, field] : names) {
		if (field_list::SameFieldName(name, fieldName)) return field;
	}
	return std::nullopt;
}

// Calls visit with the name of every %field% in a pattern, quoted text left out.
template <typename Visit>
void ForEachFieldName(std::string_view pattern, Visit&& visit) {
	bool quoted = false;
	for (size_t at = 0; at < pattern.size(); ++at) {
		const char c = pattern[at];
		if (c == '\'') {
			quoted = !quoted;
		} else if (!quoted && c == '%') {
			const size_t end = pattern.find('%', at + 1);
			if (end == std::string_view::npos) return;
			if (end > at + 1) visit(pattern.substr(at + 1, end - at - 1));
			at = end;
		}
	}
}

inline GroupFieldSet GroupFieldsIn(std::string_view pattern) {
	GroupFieldSet fields = 0;
	ForEachFieldName(pattern, [&](std::string_view name) {
		if (const std::optional<GroupField> field = GroupFieldOfName(name)) fields |= FieldBit(*field);
	});
	return fields;
}

// Whether a pattern uses a field that never splits a cover (IsLeftOutOfBlockKeys).
inline bool UsesLeftOutField(std::string_view pattern) {
	bool uses = false;
	ForEachFieldName(pattern, [&](std::string_view name) { uses = uses || IsLeftOutOfBlockKeys(name); });
	return uses;
}

// Whether a pattern uses a field of the track: any field but those of the whole group.
inline bool UsesTrackField(std::string_view pattern) {
	bool uses = false;
	ForEachFieldName(pattern, [&](std::string_view name) { uses = uses || !GroupFieldOfName(name); });
	return uses;
}

// Whether a cover text line has nothing that could split a cover: only text, the fields that never split one, and the
// fields of the whole group. Such a line neither splits nor lists, so there is nothing to choose for it.
inline bool HasNothingToSplit(const std::string& line) {
	for (const PatternChip& chip : ChipsOfPattern(line)) {
		if (chip.kind == PatternChip::Kind::Text) continue;
		if (chip.kind == PatternChip::Kind::Field && (IsLeftOutOfBlockKeys(chip.text) || GroupFieldOfName(chip.text))) continue;
		return false;
	}
	return true;
}

// What one track adds to its group's values. Only what a shown pattern uses is read (GroupFieldsIn); the rest stays
// unknown.
struct TrackFacts {
	// 0 when unknown.
	double seconds = 0;
	std::optional<uint64_t> bitrate;
	std::optional<uint64_t> size;
	std::optional<uint64_t> playcount;
};

// The patterns that give a track's facts, all but its length.
constexpr char kTrackBitratePattern[] = "[%bitrate%]";
constexpr char kTrackSizePattern[] = "[%filesize%]";
constexpr char kTrackPlaycountPattern[] = "[%play_count%]";

// A text of digits alone as a number; anything else, or a number too long, is unknown.
inline std::optional<uint64_t> WholeNumberOf(std::string_view text) {
	if (!group_values_detail::IsWholeNumber(text) || text.size() > 18) return std::nullopt;
	uint64_t number = 0;
	for (const char c : text) number = number * 10 + static_cast<uint64_t>(c - '0');
	return number;
}

// The values of one group of tracks. A value no track knows is unknown.
struct GroupValues {
	size_t tracks = 0;
	// Of the tracks that know their length.
	double seconds = 0;
	// The average, each track counting for its length; or, when no track with a bitrate knows its length, the plain
	// average.
	std::optional<uint64_t> bitrate;
	std::optional<uint64_t> size;
	std::optional<uint64_t> playcount;
};

// The facts of a playlist added up so that the values of any run of its tracks take a few steps.
class GroupValueSums {
public:
	GroupValueSums() = default;

	explicit GroupValueSums(const std::vector<TrackFacts>& facts) {
		m_before.reserve(facts.size() + 1);
		m_before.emplace_back();
		for (const TrackFacts& track : facts) {
			Totals next = m_before.back();
			next.seconds += track.seconds > 0 ? track.seconds : 0;
			if (track.bitrate) {
				next.bitrateSum += static_cast<double>(*track.bitrate);
				++next.bitrates;
				if (track.seconds > 0) {
					next.bitrateSeconds += static_cast<double>(*track.bitrate) * track.seconds;
					next.timedSeconds += track.seconds;
				}
			}
			if (track.size) {
				next.size += *track.size;
				++next.sizes;
			}
			if (track.playcount) {
				next.playcount += *track.playcount;
				++next.playcounts;
			}
			m_before.push_back(next);
		}
	}

	// The values of the tracks from first up to, not including, end. Tracks past the facts count as unknown.
	GroupValues Of(size_t first, size_t end) const {
		GroupValues values;
		values.tracks = end > first ? end - first : 0;
		if (m_before.empty()) return values;
		const size_t last = m_before.size() - 1;
		const Totals& a = m_before[(std::min)(first, last)];
		const Totals& b = m_before[(std::min)((std::max)(first, end), last)];
		values.seconds = b.seconds - a.seconds;
		if (b.timedSeconds - a.timedSeconds > 0) {
			values.bitrate = static_cast<uint64_t>(std::llround((b.bitrateSeconds - a.bitrateSeconds) / (b.timedSeconds - a.timedSeconds)));
		} else if (b.bitrates > a.bitrates) {
			values.bitrate = static_cast<uint64_t>(std::llround((b.bitrateSum - a.bitrateSum) / static_cast<double>(b.bitrates - a.bitrates)));
		}
		if (b.sizes > a.sizes) values.size = b.size - a.size;
		if (b.playcounts > a.playcounts) values.playcount = b.playcount - a.playcount;
		return values;
	}

private:
	// The totals of the tracks before one.
	struct Totals {
		double seconds = 0;
		double bitrateSum = 0;
		size_t bitrates = 0;
		double bitrateSeconds = 0;
		double timedSeconds = 0;
		uint64_t size = 0;
		size_t sizes = 0;
		uint64_t playcount = 0;
		size_t playcounts = 0;
	};
	std::vector<Totals> m_before;
};

// "48:31", "1:02:03", "2d 1:02:03", as foobar2000 writes a length (pfc::format_time).
inline std::string LengthText(uint64_t seconds) {
	const uint64_t weeks = seconds / (60 * 60 * 24 * 7);
	const uint64_t days = seconds / (60 * 60 * 24) % 7;
	const uint64_t hours = seconds / (60 * 60) % 24;
	const uint64_t minutes = seconds / 60 % 60;
	const auto twoDigits = [](uint64_t value) { return (value < 10 ? "0" : "") + std::to_string(value); };
	std::string text;
	if (weeks) text += std::to_string(weeks) + "wk ";
	if (days || weeks) text += std::to_string(days) + "d ";
	if (hours || days || weeks) text += std::to_string(hours) + ":" + twoDigits(minutes);
	else text += std::to_string(minutes);
	return text + ":" + twoDigits(seconds % 60);
}

// "412 MB", "41.2 MB", "4.12 MB", as foobar2000 writes a file size (pfc::format_file_size_short).
inline std::string SizeText(uint64_t bytes) {
	constexpr const char* units[] = { "B", "KB", "MB", "GB", "TB" };
	uint64_t scale = 1;
	size_t unit = 0;
	while (unit + 1 < std::size(units) && bytes >= scale * 1024) {
		scale *= 1024;
		++unit;
	}
	std::string text = std::to_string(bytes / scale);
	if (scale > 1 && text.size() < 3) {
		size_t digits = 3 - text.size();
		uint64_t mask = 1;
		for (size_t index = 0; index < digits; ++index) mask *= 10;
		uint64_t remaining = bytes * mask / scale % mask;
		while (digits > 0 && remaining % 10 == 0) {
			remaining /= 10;
			--digits;
		}
		if (digits > 0) {
			std::string fraction = std::to_string(remaining);
			fraction.insert(0, digits - fraction.size(), '0');
			text += "." + fraction;
		}
	}
	return text + " " + units[unit];
}

// The text a group field gives: empty when no track knows the value. trackCount gives "12 tracks" in the interface's
// language.
inline std::string GroupFieldText(GroupField field, const GroupValues& values, std::string (*trackCount)(size_t)) {
	switch (field) {
	case GroupField::Tracks: return trackCount(values.tracks);
	case GroupField::TrackCount: return std::to_string(values.tracks);
	case GroupField::Length: return values.seconds > 0 ? LengthText(static_cast<uint64_t>(values.seconds + 0.5)) : std::string();
	case GroupField::Bitrate: return values.bitrate ? std::to_string(*values.bitrate) : std::string();
	case GroupField::Size: return values.size ? SizeText(*values.size) : std::string();
	case GroupField::Playcount: return values.playcount ? std::to_string(*values.playcount) : std::string();
	}
	return {};
}

// The different values of a group's tracks as one text. Empty values are left out. Text: in the order met, three at
// most and then how many more ("A, B, C +17"). Whole numbers: in order of size, three at most, and more as a range
// ("2001–2009"); rangeFromTwo makes two a range already (the bitrate, "128–320"). everyText shows every text value, with
// no "+17": a cut line under the pointer shows all of them.
inline std::string ListedValues(const std::vector<std::string>& values, bool rangeFromTwo, bool everyText = false) {
	std::vector<std::string> distinct;
	std::unordered_set<std::string_view> met;
	for (const std::string& value : values) {
		if (!value.empty() && met.insert(value).second) distinct.push_back(value);
	}
	if (distinct.empty()) return {};
	const bool numbers = std::all_of(distinct.begin(), distinct.end(), [](const std::string& value) { return group_values_detail::IsWholeNumber(value); });
	if (!numbers) return ShortList(distinct, everyText ? distinct.size() : 3);
	std::stable_sort(distinct.begin(), distinct.end(), group_values_detail::NumberLess);
	// "1" and "01" are one number: the first met of each shows.
	const auto sameNumber = [](const std::string& a, const std::string& b) { return !group_values_detail::NumberLess(a, b) && !group_values_detail::NumberLess(b, a); };
	distinct.erase(std::unique(distinct.begin(), distinct.end(), sameNumber), distinct.end());
	if (distinct.size() == 1 || (distinct.size() <= 3 && !rangeFromTwo)) return ShortList(distinct, distinct.size());
	return distinct.front() + "\xE2\x80\x93" + distinct.back();
}

// How a cover line's value is made for a cover's tracks. A line that splits shows its value for the first track, as
// formatted whole. Where it has a field that never splits, or when it lists, it is cut into pieces as the editor cuts it
// into chips: text and the fields of the whole group show once, any other piece lists the values of all the tracks.
// A listed line that cannot stand alone lists its whole values.
struct LineValuePlan {
	struct Piece {
		std::string pattern;
		bool listed = false;
		// Shown around the listed values when there are any: the text of a field written as [Disc %discnumber%].
		std::string before;
		std::string after;
		bool rangeFromTwo = false;
	};
	std::vector<Piece> pieces;
	bool listsWhole = false;
};

inline LineValuePlan PlanLineValue(const CoverLine& line) {
	LineValuePlan plan;
	if (line.pattern.empty()) {
		plan.listsWhole = !line.splits;
		return plan;
	}
	if (line.splits && !UsesLeftOutField(line.pattern)) return plan;
	for (const PatternChip& chip : ChipsOfPattern(line.pattern)) {
		LineValuePlan::Piece piece;
		piece.pattern = PatternOfChip(chip);
		if (chip.kind == PatternChip::Kind::Field && !GroupFieldOfName(chip.text)) {
			const bool leftOut = IsLeftOutOfBlockKeys(chip.text);
			if (leftOut || !line.splits) {
				piece.listed = true;
				piece.pattern = chip.hidesWhenEmpty ? "[%" + chip.text + "%]" : "%" + chip.text + "%";
				piece.before = chip.before;
				piece.after = chip.after;
				piece.rangeFromTwo = leftOut;
			}
		} else if (chip.kind == PatternChip::Kind::Code) {
			piece.listed = line.splits ? UsesLeftOutField(chip.text) : UsesTrackField(chip.text);
		}
		plan.pieces.push_back(std::move(piece));
	}
	return plan;
}

// The value a cover line shows for the tracks from first up to, not including, end. formatPiece(piece, item) formats
// plan.pieces[piece] for one track and formatLine(item) the whole line, both with the group fields of these tracks.
// everyText as for ListedValues.
template <typename FormatPiece, typename FormatLine>
std::string LineValueOf(const LineValuePlan& plan, size_t first, size_t end, FormatPiece&& formatPiece, FormatLine&& formatLine, bool everyText = false) {
	if (plan.listsWhole) {
		std::vector<std::string> values;
		for (size_t item = first; item < end; ++item) values.push_back(formatLine(item));
		return ListedValues(values, false, everyText);
	}
	if (plan.pieces.empty()) return formatLine(first);
	std::string text;
	for (size_t index = 0; index < plan.pieces.size(); ++index) {
		const LineValuePlan::Piece& piece = plan.pieces[index];
		if (!piece.listed) {
			text += formatPiece(index, first);
			continue;
		}
		std::vector<std::string> values;
		for (size_t item = first; item < end; ++item) values.push_back(formatPiece(index, item));
		const std::string listed = ListedValues(values, piece.rangeFromTwo, everyText);
		if (!listed.empty()) text += piece.before + listed + piece.after;
	}
	return text;
}

// The header lines, label rows and right ends formatted again once the tracks are grouped: the lines that use a field
// of the whole group, whose keys hold the placeholder, and the right ends that show. Each place names its pattern in
// patterns, or nothing.
struct GroupTextPlan {
	struct Line {
		std::optional<size_t> text;
		std::optional<size_t> end;
	};
	std::vector<std::string> patterns;
	std::vector<Line> headers;
	// Per label level.
	std::vector<Line> labels;
};

inline GroupTextPlan PlanGroupTexts(const GroupPreset& preset) {
	GroupTextPlan plan;
	const auto add = [&](const std::string& pattern) {
		const auto found = std::find(plan.patterns.begin(), plan.patterns.end(), pattern);
		if (found != plan.patterns.end()) return static_cast<size_t>(found - plan.patterns.begin());
		plan.patterns.push_back(pattern);
		return plan.patterns.size() - 1;
	};
	const auto planLine = [&](const std::string& pattern, const RightEnd& end) {
		GroupTextPlan::Line line;
		if (GroupFieldsIn(pattern) != 0) line.text = add(pattern);
		if (ShowsRightEnd(end)) line.end = add(end.pattern);
		return line;
	};
	for (const HeaderLine& header : preset.headerLines) plan.headers.push_back(planLine(header.pattern, header.end));
	for (const LabelLine& label : preset.labelLines) plan.labels.push_back(planLine(label.pattern, label.end));
	return plan;
}

// The group fields that the preset shows, through its texts and its cover lines: the values to read for the tracks.
inline GroupFieldSet GroupFieldsShown(const GroupPreset& preset, const CoverLines& cover, const GroupTextPlan& plan) {
	GroupFieldSet fields = 0;
	for (const std::string& pattern : plan.patterns) fields |= GroupFieldsIn(pattern);
	for (const CoverLine& line : cover.lines) fields |= GroupFieldsIn(line.pattern.empty() ? preset.coverPattern : line.pattern);
	return fields;
}

// Sets what the model's headers and label rows show (GroupModel::SetAlbumShown, SetLabelShown), on a model just built:
// the texts it was grouped by stay where the plan names no pattern. A right end the plan names no pattern for is
// cleared, so the plan may change after the model was built (a line's right end hidden). format(pattern, item,
// values) formats plan.patterns[pattern] for the track item with values for the group fields.
template <typename Format>
void ShowGroupTexts(GroupModel& model, const GroupTextPlan& plan, const GroupValueSums& sums, Format&& format) {
	const bool anyHeader = std::any_of(plan.headers.begin(), plan.headers.end(), [](const GroupTextPlan::Line& line) { return line.text || line.end; });
	for (size_t album = 0; album < model.AlbumCount(); ++album) {
		const GroupModel::Album& shown = model.AlbumAt(album);
		if (!anyHeader) {
			if (!shown.ends.empty()) model.SetAlbumShown(album, shown.key, {});
			continue;
		}
		const auto [first, end] = model.AlbumItems(album);
		const GroupValues values = sums.Of(first, end);
		std::vector<std::string> lines = SplitKeyParts(shown.key);
		std::vector<std::string> ends(lines.size());
		for (size_t line = 0; line < lines.size() && line < plan.headers.size(); ++line) {
			if (plan.headers[line].text) lines[line] = format(*plan.headers[line].text, first, values);
			if (plan.headers[line].end) ends[line] = format(*plan.headers[line].end, first, values);
		}
		model.SetAlbumShown(album, JoinKeyParts(lines), std::move(ends));
	}
	for (size_t item = 0; item < model.ItemCount(); ++item) {
		const std::span<const GroupModel::LabelLine> lines = model.LabelLinesOf(item);
		for (size_t line = 0; line < lines.size(); ++line) {
			const size_t level = lines[line].level;
			const auto [text, end] = level < plan.labels.size() ? plan.labels[level] : GroupTextPlan::Line{};
			if (!text && !end) {
				if (!lines[line].end.empty()) model.SetLabelShown(item, line, lines[line].text, std::string());
				continue;
			}
			const auto [first, last] = model.SectionItems(item, level);
			const GroupValues values = sums.Of(first, last);
			model.SetLabelShown(item, line, text ? format(*text, item, values) : lines[line].text, end ? format(*end, item, values) : std::string());
		}
	}
}
