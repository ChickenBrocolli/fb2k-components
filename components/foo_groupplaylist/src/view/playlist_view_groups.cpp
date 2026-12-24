#include "stdafx.h"

#include "view/playlist_view_internal.h"
#include "view/block_key_hook.h"

namespace {

// What the tracks add to the values of the group fields given (group_values.h). The length is always read.
std::vector<TrackFacts> ReadTrackFacts(const metadb_handle_list& tracks, GroupFieldSet fields) {
	const auto compile = [](const char* pattern) {
		titleformat_object::ptr script;
		titleformat_compiler::get()->compile_safe(script, pattern);
		return script;
	};
	const titleformat_object::ptr bitrate = (fields & FieldBit(GroupField::Bitrate)) ? compile(kTrackBitratePattern) : titleformat_object::ptr();
	const titleformat_object::ptr size = (fields & FieldBit(GroupField::Size)) ? compile(kTrackSizePattern) : titleformat_object::ptr();
	const titleformat_object::ptr playcount = (fields & FieldBit(GroupField::Playcount)) ? compile(kTrackPlaycountPattern) : titleformat_object::ptr();
	std::vector<TrackFacts> facts(tracks.get_count());
	pfc::string8_fastalloc text;
	const auto read = [&](const metadb_handle_ptr& track, const titleformat_object::ptr& script) {
		track->format_title(nullptr, text, script, nullptr);
		return WholeNumberOf(text.c_str());
	};
	for (t_size index = 0; index < tracks.get_count(); ++index) {
		const metadb_handle_ptr& track = tracks[index];
		facts[index].seconds = track->get_length();
		if (bitrate.is_valid()) facts[index].bitrate = read(track, bitrate);
		if (size.is_valid()) facts[index].size = read(track, size);
		if (playcount.is_valid()) facts[index].playcount = read(track, playcount);
	}
	return facts;
}

} // namespace

void PlaylistView::ChoosePreset(size_t index) {
	if (index < m_presets.size()) Choose({ index, false });
}

void PlaylistView::ChooseUngrouped() {
	Choose({ m_activePreset, true });
}

void PlaylistView::Choose(const Grouping& grouping) {
	if (RememberPlaylistGrouping(grouping.ungrouped ? std::string(kUngroupedPresetMark) : m_presets[grouping.preset].name)) {
		ShowStoredGrouping();
	} else {
		m_default = grouping;
		UseGrouping(grouping);
	}
	// Before the sort: until then the panel may show a choice of the Groups page, and the sort goes by the preset shown.
	TakeGroupsMenuChoice();
	if (!grouping.ungrouped && m_headerSort.SortedByColumn(ActivePlaylistGuid())) SortByActivePreset();
}

void PlaylistView::ChooseDefault() {
	const t_size playlist = m_playlists->get_active_playlist();
	if (playlist != pfc_infinite) playlist_manager_v2::get()->playlist_remove_property(playlist, guid_playlist_preset);
	ShowStoredGrouping();
	TakeGroupsMenuChoice();
	// By the default itself: the panel may still show a choice of the Groups page in its place.
	if (!m_default.ungrouped && m_headerSort.SortedByColumn(ActivePlaylistGuid())) SortByPreset(m_presets[m_default.preset]);
}

void PlaylistView::ShowStoredGrouping() {
	for (PlaylistView* view : LiveViews()) view->UseGrouping(view->ReadActiveGrouping());
}

bool PlaylistView::FollowsDefault() const {
	return m_followsDefault && !m_pageChoiceIsOwn;
}

void PlaylistView::SetDefaultPreset(const char* name) {
	if (const std::optional<size_t> index = FindPresetByName(m_presets, name)) {
		m_default = { *index, false };
		if (m_followsDefault) UseGrouping(m_default);
	}
}

void PlaylistView::SetDefaultUngrouped() {
	m_default.ungrouped = true;
	if (m_followsDefault) UseGrouping(m_default);
}

void PlaylistView::UseGrouping(const Grouping& grouping) {
	if (grouping.ungrouped) {
		SetUngrouped();
	} else if (grouping.preset != m_activePreset || m_ungrouped) {
		SelectPreset(grouping.preset);
	}
}

bool PlaylistView::RememberPlaylistGrouping(const std::string& name) {
	if (!m_settings.presetPerPlaylist) return false;
	const t_size playlist = m_playlists->get_active_playlist();
	if (playlist == pfc_infinite) return false;
	SetPlaylistPreset(playlist, name);
	return true;
}

// A preset picked but not saved any more counts as none: the playlist shows the default.
std::optional<PlaylistView::Grouping> PlaylistView::PlaylistOwnGrouping(t_size playlist) const {
	if (!m_settings.presetPerPlaylist || playlist == pfc_infinite) return std::nullopt;
	const std::optional<std::string> name = PickedPreset(playlist);
	if (!name) return std::nullopt;
	if (*name == kUngroupedPresetMark) return Grouping{ m_activePreset, true };
	const std::optional<size_t> index = FindPresetByName(m_presets, *name);
	if (!index) return std::nullopt;
	return Grouping{ *index, false };
}

// A playlist that had a preset chosen for it shows that preset. Other playlists show the panel's default. A choice for
// the playlist on the Groups page, not applied yet, shows over either.
// The caller builds the groups of the new playlist next, so the preset is shown without building them first.
void PlaylistView::ApplyPlaylistPreset() {
	pfc::vartoggle_t<bool> buildLater(m_groupsBuiltNext, true);
	const Grouping grouping = ReadActiveGrouping();
	ShowPageChoice();
	UseGrouping(grouping);
}

PlaylistView::Grouping PlaylistView::ReadActiveGrouping() {
	const std::optional<Grouping> own = PlaylistOwnGrouping(m_playlists->get_active_playlist());
	m_followsDefault = !own;
	return own ? *own : m_default;
}

void PlaylistView::SortByActivePreset() {
	SortByPreset(ShownPreset());
}

void PlaylistView::SortByPreset(const GroupPreset& preset) {
	ForgetHeaderSort();
	SortPlaylist(preset.sortPattern.c_str(), false);
}

void PlaylistView::SelectPreset(size_t index) {
	if (index >= m_presets.size()) return;
	CaptureColumnWidths();
	m_activePreset = index;
	m_ungrouped = false;
	ShowGrouping();
}

void PlaylistView::SetUngrouped() {
	if (m_ungrouped) return;
	CaptureColumnWidths();
	m_ungrouped = true;
	ShowGrouping();
}

const GroupPreset& PlaylistView::ShownPreset() const {
	return m_pageChoice ? m_pageChoice->preset : m_presets[m_activePreset];
}

bool PlaylistView::ShowsGroups() const {
	return m_pageChoice || !m_ungrouped;
}

std::optional<size_t> PlaylistView::ShownPresetIndex() const {
	if (!ShowsGroups()) return std::nullopt;
	if (!m_pageChoice) return m_activePreset;
	return m_pageChoice->savedName.empty() ? std::nullopt : FindPresetByName(m_presets, m_pageChoice->savedName);
}

// The panel's look is rebuilt only when the choice makes it look different: after Apply the panel's own preset is the
// one the choice showed, so nothing moves.
void PlaylistView::ShowPageChoice() {
	const auto own = [&]() -> std::optional<PresetPreview> {
		if (m_ungrouped) return std::nullopt;
		return PresetPreview{ m_presets[m_activePreset], m_presets[m_activePreset].name };
	};
	const std::optional<PresetPreview> before = m_pageChoice ? m_pageChoice : own();
	const std::string playlist = ActivePlaylistKey();
	std::optional<PresetPreview> choice = PreviewFor(GroupsPageChoices(), playlist, m_followsDefault);
	m_pageChoiceIsOwn = PreviewFor(GroupsPageChoices(), playlist, false).has_value();
	const bool looksSame = LooksSame(before, choice ? choice : own());
	if (!looksSame) CaptureColumnWidths();
	m_pageChoice = std::move(choice);
	if (!looksSame) ShowGrouping();
}

void PlaylistView::ShowGrouping() {
	EndCoverLineFlow();
	const GroupPreset& preset = ShownPreset();
	auto compiler = titleformat_compiler::get();
	const auto compileAll = [&](const std::vector<std::string>& patterns) {
		std::vector<titleformat_object::ptr> scripts;
		for (const std::string& pattern : patterns) {
			titleformat_object::ptr script;
			compiler->compile_safe(script, WithColorMarks(pattern).c_str());
			scripts.push_back(script);
		}
		return scripts;
	};
	const std::vector<std::string> headerPatterns = HeaderPatterns(preset);
	m_headerScripts = compileAll(headerPatterns);
	const std::vector<std::string> labelPatterns = LabelPatterns(preset);
	m_subgroupScripts = compileAll(labelPatterns);
	m_groupFieldsInKeys = false;
	for (const auto* patterns : { &headerPatterns, &labelPatterns }) {
		for (const std::string& pattern : *patterns) m_groupFieldsInKeys = m_groupFieldsInKeys || GroupFieldsIn(pattern) != 0;
	}
	LoadInfoLines();
	if (m_hWnd) {
		ShowGroupingColumns();
		if (!m_groupsBuiltNext) OnPlaylistContentChanged();
	}
}

bool PlaylistView::ShowsCovers() const {
	return ShowsGroups() && ShowsCoverImage(ShownPreset().coverDisplay);
}

void PlaylistView::ShowGroupingColumns() {
	const bool coverShown = GetSubItemWidth(kCoverColumn) > 0;
	if (coverShown != ShowsCovers()) ResizeColumn(kCoverColumn, ShowsCovers() ? ScreenWidth(CoverColumnWidthAt96Dpi()) : 0);
	ShowInfoColumn(ShowsGroups() && m_blockLineCount > 0);
	FitTrackColumns();
}

void PlaylistView::ShowInfoColumn(bool show) {
	const bool shown = GetSubItemWidth(kInfoColumn) > 0;
	if (show == shown) return;
	if (shown) m_layout.infoWidth = ColumnWidthAt96Dpi(kInfoColumn);
	ResizeColumn(kInfoColumn, show ? ScreenWidth(m_layout.infoWidth) : 0);
}

// The lines beside the covers (ResolveCoverLines) and, with them, what splits the covers. Also the texts formatted again
// once the tracks are grouped (PlanGroupTexts).
void PlaylistView::LoadInfoLines() {
	const GroupPreset& preset = ShownPreset();
	auto compiler = titleformat_compiler::get();
	const auto compile = [&](const std::string& pattern) {
		titleformat_object::ptr script;
		compiler->compile_safe(script, WithColorMarks(pattern).c_str());
		return script;
	};
	m_coverLines = ResolveCoverLines(preset);
	m_blockScript = compile(m_coverLines.text);
	m_blockKeyPlan = PlanBlockKey(preset, m_coverLines);
	m_blockKeyScripts.clear();
	for (const std::string& pattern : m_blockKeyPlan.patterns) m_blockKeyScripts.push_back(compile(pattern));
	m_coverLineScripts.clear();
	m_coverLineLabels.clear();
	m_coverValuePlans.clear();
	m_coverPieceScripts.clear();
	for (const CoverLine& line : m_coverLines.lines) {
		m_coverLineScripts.push_back(line.piece ? titleformat_object::ptr() : compile(line.pattern));
		m_coverLineLabels.push_back(std::wstring(pfc::stringcvt::string_os_from_utf8(CoverLineNameText(line.name).c_str()).get_ptr()));
		m_coverValuePlans.push_back(PlanLineValue(line));
		m_coverPieceScripts.emplace_back();
		for (const LineValuePlan::Piece& piece : m_coverValuePlans.back().pieces) m_coverPieceScripts.back().push_back(compile(piece.pattern));
	}
	m_blockLineCount = static_cast<int>(m_coverLines.lines.size());
	m_groupTextPlan = PlanGroupTexts(preset);
	m_groupTextScripts.clear();
	for (const std::string& pattern : m_groupTextPlan.patterns) m_groupTextScripts.push_back(compile(pattern));
	m_groupFieldsShown = GroupFieldsShown(preset, m_coverLines, m_groupTextPlan);
}

// The presets may read otherwise under the same names, so the panel is laid out again even for the same one. A playlist
// whose own preset is gone shows the default from now on, as it does once it is opened again (PlaylistOwnGrouping).
void PlaylistView::OnGroupPresetsChanged(const std::vector<std::pair<std::string, std::string>>& renames) {
	CaptureColumnWidths();
	ReloadPresets(renames);
	const Grouping grouping = ReadActiveGrouping();
	m_activePreset = grouping.preset;
	m_ungrouped = grouping.ungrouped;
	ShowGrouping();
}

// The shown preset and the default are kept by name, the new name for a renamed one. One that is gone gives the first.
void PlaylistView::ReloadPresets(const std::vector<std::pair<std::string, std::string>>& renames) {
	const std::string activeName = m_presets[m_activePreset].name;
	const std::string defaultName = m_presets[m_default.preset].name;
	m_presets = LoadPresets(m_settings);
	m_activePreset = PresetIndexNow(m_presets, activeName, renames);
	m_default.preset = PresetIndexNow(m_presets, defaultName, renames);
}

// Formats a pattern the panel shows. Text of colour marks alone reads as empty: it shows nothing, so it is no label.
void PlaylistView::FormatShown(size_t item, const titleformat_object::ptr& script, pfc::string_base& out, titleformat_hook* hook) const {
	m_playlists->activeplaylist_item_format_title(item, hook, out, script, nullptr, playback_control::display_level_none);
	if (HasColorMarks(out.c_str()) && WithoutColorMarks(out.c_str()).empty()) out.reset();
}

// Keys ignore playback state, so starting or stopping a track never moves a boundary.
void PlaylistView::RebuildGroups() {
	const t_size count = m_playlists->activeplaylist_get_item_count();
	std::vector<std::string> albumKeys(count), blockKeys(count);
	BlockKeyHook blockKeyHook;
	// With no values it gives the placeholder of the fields of a whole group.
	GroupValueHook placeholderHook;
	titleformat_hook* const lineHook = m_groupFieldsInKeys ? &placeholderHook : nullptr;
	pfc::string8_fastalloc formatted;
	std::vector<std::string> headerLines(m_headerScripts.size());
	// Without groups every key is empty: one group, one block, no labels. Nothing is formatted.
	for (t_size item = 0; item < count && ShowsGroups(); ++item) {
		for (size_t line = 0; line < m_headerScripts.size(); ++line) {
			FormatShown(item, m_headerScripts[line], formatted, lineHook);
			headerLines[line] = formatted.c_str();
		}
		albumKeys[item] = JoinKeyParts(headerLines);
		blockKeys[item] = BlockKey(m_blockKeyPlan, [&](size_t pattern) {
			FormatShown(item, m_blockKeyScripts[pattern], formatted, &blockKeyHook);
			return std::string(formatted.c_str());
		});
	}
	std::vector<GroupModel::Keys> subgroupTexts(ShowsGroups() ? m_subgroupScripts.size() : 0, GroupModel::Keys(count));
	for (size_t level = 0; level < subgroupTexts.size(); ++level) {
		for (t_size item = 0; item < count; ++item) {
			FormatShown(item, m_subgroupScripts[level], formatted, lineHook);
			subgroupTexts[level][item] = formatted.c_str();
		}
	}
	m_groups.Rebuild(albumKeys, blockKeys, subgroupTexts, ShownPreset().hideUniformLabels);
	m_groupSums = {};
	m_groupFieldsRead = 0;
	if (ShowsGroups()) {
		metadb_handle_list tracks;
		m_playlists->activeplaylist_get_all_items(tracks);
		m_groupSums = GroupValueSums(ReadTrackFacts(tracks, m_groupFieldsShown));
		m_groupFieldsRead = m_groupFieldsShown;
	}
	UpdateGroupTexts();
	UpdateCoverLineValues();
	UpdateBlocksWithoutArt();
}

// The right ends are shown even when a label's section holds every track under the header: in the artist presets the
// header is the artist and the label is the album, and every album shows its own count.
void PlaylistView::UpdateGroupTexts() {
	if (!ShowsGroups()) return;
	ReadMissingGroupValues();
	GroupValueHook hook;
	pfc::string8_fastalloc text;
	ShowGroupTexts(m_groups, m_groupTextPlan, m_groupSums, [&](size_t pattern, size_t item, const GroupValues& values) {
		hook.SetValues(&values);
		FormatShown(item, m_groupTextScripts[pattern], text, &hook);
		return std::string(text.c_str());
	});
}

// A field of the whole group shown since the tracks were read (a preset edited without grouping
// again) has no values yet: the tracks are read again for every field shown.
void PlaylistView::ReadMissingGroupValues() {
	if ((m_groupFieldsShown & ~m_groupFieldsRead) == 0) return;
	metadb_handle_list tracks;
	m_playlists->activeplaylist_get_all_items(tracks);
	m_groupSums = GroupValueSums(ReadTrackFacts(tracks, m_groupFieldsShown));
	m_groupFieldsRead = m_groupFieldsShown;
}

bool PlaylistView::IsPlayingItem(size_t item) const {
	t_size playlist = 0;
	t_size index = 0;
	return m_playlists->get_playing_item_location(&playlist, &index) && playlist == m_playlists->get_active_playlist() && index == item;
}

std::pair<size_t, size_t> PlaylistView::SectionRangeOf(size_t item, size_t level) const {
	return m_groups.SectionItems(item, level);
}
