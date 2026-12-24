#include "stdafx.h"

#include <map>

#include "preset_editor/preset_preview.h"
#include "groups/cover_line_looks.h"
#include "groups/group_keys.h"
#include "groups/group_values.h"
#include "text/text_parts.h"
#include "view/block_key_hook.h"
#include "view/cover_line_name.h"
#include "language/ui_language.h"

namespace {

// Formats patterns for tracks, each pattern compiled once. A field of the whole group (group_values.h) gives a placeholder
// in a key and its value in a shown text; a block key also leaves out the fields that never split a cover.
class Formatter {
public:
	enum class For { Key, BlockKey, Shown };

	std::string Format(const PreviewTrack& track, const std::string& pattern, For use = For::Shown, const GroupValues* values = nullptr) {
		m_valueHook.SetValues(values);
		titleformat_hook* const hook = use == For::BlockKey ? &m_blockKeyHook : use == For::Key ? &m_keyHook : &m_valueHook;
		return WithoutColorMarks(FormatRaw(track, pattern, hook).c_str());
	}

	// No hook and colour marks kept: for a track's facts and a piece of a line.
	std::string FormatRaw(const PreviewTrack& track, const std::string& pattern, titleformat_hook* hook = nullptr) {
		titleformat_object::ptr& script = m_scripts[pattern];
		if (script.is_empty()) titleformat_compiler::get()->compile_safe(script, WithColorMarks(pattern).c_str());
		pfc::string8 text;
		if (track.sample) script->run_hook(track.sample->location, &track.sample->info, hook, text, nullptr);
		else track.handle->format_title(hook, text, script, nullptr);
		return text.c_str();
	}

	GroupValueHook& ValueHook(const GroupValues* values) {
		m_valueHook.SetValues(values);
		return m_valueHook;
	}

private:
	std::map<std::string, titleformat_object::ptr> m_scripts;
	BlockKeyHook m_blockKeyHook;
	GroupValueHook m_keyHook;
	GroupValueHook m_valueHook;
};

std::string HeaderKey(Formatter& formatter, const PreviewTrack& track, const GroupPreset& preset) {
	std::vector<std::string> values;
	for (const HeaderLine& line : preset.headerLines) values.push_back(formatter.Format(track, line.pattern, Formatter::For::Key));
	return JoinKeyParts(values);
}

// What the tracks add to the values of the group fields given, as the panel reads them.
std::vector<TrackFacts> ReadTrackFacts(Formatter& formatter, const PreviewTracks& tracks, GroupFieldSet fields) {
	std::vector<TrackFacts> facts(tracks.size());
	for (size_t index = 0; index < tracks.size(); ++index) {
		facts[index].seconds = tracks[index].Length();
		if (fields & FieldBit(GroupField::Bitrate)) facts[index].bitrate = WholeNumberOf(formatter.FormatRaw(tracks[index], kTrackBitratePattern));
		if (fields & FieldBit(GroupField::Size)) facts[index].size = WholeNumberOf(formatter.FormatRaw(tracks[index], kTrackSizePattern));
		if (fields & FieldBit(GroupField::Playcount)) facts[index].playcount = WholeNumberOf(formatter.FormatRaw(tracks[index], kTrackPlaycountPattern));
	}
	return facts;
}

// The cover lines the preset shows and where its covers split, as the panel reads them (ResolveCoverLines, PlanBlockKey),
// with the editor's line each cover line comes from.
struct CoverReading {
	CoverLines cover;
	BlockKeyPlan plan;
	std::vector<size_t> editorLines;

	CoverReading(const GroupPreset& preset, const std::vector<PresetLine>& lines)
		: cover(ResolveCoverLines(preset)), plan(PlanBlockKey(preset, cover)), editorLines(LinesOfCoverText(lines)) {}

	// SIZE_MAX for a line that comes from none.
	size_t EditorLine(const CoverLine& line) const {
		return line.source < editorLines.size() ? editorLines[line.source] : SIZE_MAX;
	}
};

std::string TrackBlockKey(Formatter& formatter, const PreviewTrack& track, const BlockKeyPlan& plan) {
	return BlockKey(plan, [&](size_t pattern) { return formatter.Format(track, plan.patterns[pattern], Formatter::For::BlockKey); });
}

// The value of each cover line for the tracks from first up to end, as the panel makes it (LineValueOf).
std::vector<std::string> LineValues(Formatter& formatter, const PreviewTracks& tracks, size_t first, size_t end, const CoverLines& cover,
                                    const GroupValues& values) {
	std::vector<std::string> texts;
	for (const CoverLine& line : cover.lines) {
		const LineValuePlan plan = PlanLineValue(line);
		texts.push_back(WithoutColorMarks(LineValueOf(plan, first, end,
			[&](size_t piece, size_t item) { return formatter.FormatRaw(tracks[item], plan.pieces[piece].pattern, &formatter.ValueHook(&values)); },
			[&](size_t item) {
				return CoverLineText(line, [&] { return formatter.FormatRaw(tracks[item], line.pattern, &formatter.ValueHook(&values)); },
					[&] { return PatternLines(formatter.FormatRaw(tracks[item], cover.text, &formatter.ValueHook(&values)), cover.lineBreak); });
			}).c_str()));
	}
	return texts;
}

// The lines of a kind the preset keeps (PresetWithLines): those with a pattern, in order.
std::vector<size_t> KeptLinesOfKind(const std::vector<PresetLine>& lines, PresetLineKind kind) {
	std::vector<size_t> kept;
	for (size_t line = 0; line < lines.size(); ++line) {
		if (lines[line].kind == kind && !lines[line].pattern.empty()) kept.push_back(line);
	}
	return kept;
}

// The most tracks of the playlist looked through for a label row; past them the answer is "maybe", taken as yes.
constexpr t_size kLabelScanLimit = 50000;

// Whether the tracks, grouped by the preset as the panel groups them, show any label row. Nothing when stop was set.
std::optional<bool> TracksHaveLabelRows(const metadb_handle_list& tracks, const GroupPreset& preset, const std::vector<PresetLine>& lines,
                                        const std::atomic<bool>& stop) {
	const std::vector<size_t> labelLines = KeptLinesOfKind(lines, PresetLineKind::Label);
	if (labelLines.empty()) return false;
	const BlockKeyPlan plan = PlanBlockKey(preset);
	Formatter formatter;
	GroupModel::Keys albumKeys;
	GroupModel::Keys blockKeys;
	std::vector<GroupModel::Keys> labelTexts(labelLines.size());
	for (size_t index = 0; index < tracks.get_count(); ++index) {
		if (stop) return std::nullopt;
		albumKeys.push_back(HeaderKey(formatter, tracks[index], preset));
		blockKeys.push_back(TrackBlockKey(formatter, tracks[index], plan));
		for (size_t level = 0; level < labelLines.size(); ++level) labelTexts[level].push_back(formatter.Format(tracks[index], lines[labelLines[level]].pattern, Formatter::For::Key));
	}
	GroupModel model;
	model.Rebuild(albumKeys, blockKeys, labelTexts, preset.hideUniformLabels);
	return model.LabelLineCount() > 0;
}

// A track's handle is the same object wherever the track shows, so the handles tell whether two lists share a track.
std::vector<const metadb_handle*> SortedHandles(metadb_handle_list_cref tracks) {
	std::vector<const metadb_handle*> handles(tracks.get_count());
	for (size_t index = 0; index < handles.size(); ++index) handles[index] = tracks[index].get_ptr();
	std::sort(handles.begin(), handles.end());
	return handles;
}

} // namespace

void LabelRowScan::TakePlaylist() {
	auto playlists = playlist_manager::get();
	m_tooMany = playlists->activeplaylist_get_item_count() > kLabelScanLimit;
	m_tracks.remove_all();
	if (!m_tooMany) playlists->activeplaylist_get_all_items(m_tracks);
	m_sortedTracks = SortedHandles(m_tracks);
}

std::optional<bool> LabelRowScan::Answer(const GroupPreset& preset, const std::vector<PresetLine>& lines, std::function<void()> arrived) {
	if (m_tooMany) return true;
	if (KeptLinesOfKind(lines, PresetLineKind::Label).empty()) return false;
	const std::string key = LabelScanKey(preset, lines);
	if (const std::optional<bool> known = m_answers.Find(key)) return known;
	m_arrived = std::move(arrived);
	if (key == m_scanning) return std::nullopt;
	// One look at a time: the look for an older preset stops.
	if (m_stop) *m_stop = true;
	m_worker.flush();
	m_scanning = key;
	auto stop = std::make_shared<std::atomic<bool>>(false);
	m_stop = stop;
	auto answer = std::make_shared<std::optional<bool>>();
	m_worker += { [tracks = m_tracks, preset, lines, stop, answer] { *answer = TracksHaveLabelRows(tracks, preset, lines, *stop); },
		[this, key, answer] {
			if (key != m_scanning) return;
			m_scanning.clear();
			if (!*answer) return;
			m_answers.Keep(key, **answer);
			Arrived();
		} };
	return std::nullopt;
}

// When tags of the scanned tracks changed, every answer may be wrong now, and the one being looked for too. A change to
// other tracks, such as a play count anywhere in the library, changes no answer.
void LabelRowScan::on_changed_sorted(metadb_handle_list_cref items, bool) {
	if (m_tooMany || !SortedListsShare(m_sortedTracks, SortedHandles(items))) return;
	if (m_stop) *m_stop = true;
	m_worker.flush();
	m_scanning.clear();
	m_answers.Clear();
	Arrived();
}

// Called from a copy: asking again may set another.
void LabelRowScan::Arrived() {
	const std::function<void()> arrived = m_arrived;
	if (arrived) arrived();
}

PreviewTracks PreviewTracksAroundFocus(const GroupPreset& preset, size_t limit, size_t fill) {
	PreviewTracks tracks;
	auto playlists = playlist_manager::get();
	const t_size count = playlists->activeplaylist_get_item_count();
	if (count == 0 || limit == 0) return tracks;
	t_size focus = playlists->activeplaylist_get_focus_item();
	if (focus >= count) focus = 0;
	Formatter formatter;
	const auto item = [&](t_size index) { return playlists->activeplaylist_get_item_handle(index); };
	const std::string key = HeaderKey(formatter, item(focus), preset);
	t_size first = focus;
	t_size last = focus;
	bool grew = true;
	while (grew && last - first + 1 < limit) {
		grew = false;
		if (first > 0 && HeaderKey(formatter, item(first - 1), preset) == key) {
			--first;
			grew = true;
		}
		if (last - first + 1 < limit && last + 1 < count && HeaderKey(formatter, item(last + 1), preset) == key) {
			++last;
			grew = true;
		}
	}
	while (last + 1 < count && last - first + 1 < fill) ++last;
	for (t_size index = first; index <= last; ++index) tracks.emplace_back(item(index));
	return tracks;
}

PreviewData BuildPreview(const PreviewTracks& tracks, const GroupPreset& preset, const std::vector<PresetLine>& lines) {
	PreviewData data;
	if (tracks.empty()) {
		data.empty = Tr("(the playlist is empty)");
		return data;
	}
	Formatter formatter;
	const CoverReading reading(preset, lines);
	GroupModel::Keys albumKeys;
	GroupModel::Keys blockKeys;
	for (const size_t line : KeptLinesOfKind(lines, PresetLineKind::Header)) {
		data.headerLines.push_back({ line, ShowsRightEnd(preset.headerLines[data.headerLines.size()].end) });
	}
	data.labelLines = KeptLinesOfKind(lines, PresetLineKind::Label);
	std::vector<GroupModel::Keys> labelTexts(data.labelLines.size());
	for (size_t index = 0; index < tracks.size(); ++index) {
		const PreviewTrack& track = tracks[index];
		albumKeys.push_back(HeaderKey(formatter, track, preset));
		blockKeys.push_back(TrackBlockKey(formatter, track, reading.plan));
		for (size_t level = 0; level < data.labelLines.size(); ++level) labelTexts[level].push_back(formatter.Format(track, lines[data.labelLines[level]].pattern, Formatter::For::Key));
		data.tracks.push_back({ formatter.Format(track, "[%tracknumber%]"), formatter.Format(track, "%title%"), formatter.Format(track, "[%length%]") });
	}
	data.model.Rebuild(albumKeys, blockKeys, labelTexts, preset.hideUniformLabels);

	// The header lines, label rows and right ends as the panel shows them (ShowGroupTexts).
	const GroupTextPlan textPlan = PlanGroupTexts(preset);
	const GroupValueSums sums(ReadTrackFacts(formatter, tracks, GroupFieldsShown(preset, reading.cover, textPlan)));
	ShowGroupTexts(data.model, textPlan, sums, [&](size_t pattern, size_t item, const GroupValues& values) {
		return formatter.Format(tracks[item], textPlan.patterns[pattern], Formatter::For::Shown, &values);
	});
	for (size_t album = 0; album < data.model.AlbumCount(); ++album) {
		PreviewData::Album shown;
		shown.headers = SplitKeyParts(data.model.AlbumAt(album).key);
		for (size_t line = 0; line < shown.headers.size(); ++line) shown.headerEnds.push_back(data.model.AlbumAt(album).EndOfLine(line));
		data.albums.push_back(std::move(shown));
	}
	data.infoRows = reading.cover.lines.size();
	std::vector<std::vector<std::string>> values(data.model.BlockCount());
	for (size_t block = 0; block < data.model.BlockCount(); ++block) {
		const GroupModel::Block& range = data.model.BlockAt(block);
		const auto [first, end] = data.model.BlockItems(block);
		PreviewData::Block shown;
		shown.track = tracks[first];
		values[block] = LineValues(formatter, tracks, first, end, reading.cover, sums.Of(first, end));
		shown.split = range.firstItem != data.model.AlbumAt(range.album).firstItem;
		data.blocks.push_back(std::move(shown));
	}
	// Within a group, each line is compared with the same line of the cover above (cover_line_looks.h).
	for (size_t album = 0; album < data.model.AlbumCount(); ++album) {
		const size_t first = data.model.AlbumAt(album).firstBlock;
		const size_t end = data.model.AlbumBlockEnd(album);
		const std::vector<std::vector<CoverLineLook>> looks = CoverLineLooks({ values.begin() + static_cast<std::ptrdiff_t>(first), values.begin() + static_cast<std::ptrdiff_t>(end) });
		for (size_t block = first; block < end; ++block) {
			for (size_t index = 0; index < reading.cover.lines.size(); ++index) {
				const CoverLine& line = reading.cover.lines[index];
				std::string& text = values[block][index];
				if (text.empty() && !line.takesRow) continue;
				data.blocks[block].rows.push_back({ reading.EditorLine(line), CoverLineNameText(line.name), std::move(text), LookOfLine(looks[block - first], index) == CoverLineLook::Dimmed });
			}
		}
	}
	data.labelRowShown = data.model.LabelLineCount() > 0;
	return data;
}
