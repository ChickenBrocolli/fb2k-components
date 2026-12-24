#include "stdafx.h"

#include "view/playlist_view_internal.h"

namespace {

DWORD HeaderFormat(ColumnAlignment alignment) {
	return alignment == ColumnAlignment::Right ? HDF_RIGHT : alignment == ColumnAlignment::Center ? HDF_CENTER : HDF_LEFT;
}

} // namespace

// The columns stored with the playlists, once however many panels there are: a second pass would find the new names, and
// two columns that swapped names would swap back.
void PlaylistView::RenamePlaylistColumns(const std::vector<std::pair<std::string, std::string>>& renames) {
	if (renames.empty()) return;
	auto playlists = playlist_manager_v5::get();
	for (t_size playlist = 0; playlist < playlists->get_playlist_count(); ++playlist) {
		std::optional<ColumnLayout> own = PlaylistColumns(playlist);
		if (!own) continue;
		RenameColumns(*own, renames);
		SetPlaylistColumns(playlist, *own);
	}
}

// What this panel shows and remembers; the playlists' own columns are RenamePlaylistColumns's.
// A renamed column keeps its place in the layout. A deleted column leaves the layout.
void PlaylistView::OnCustomColumnsChanged(const std::vector<std::pair<std::string, std::string>>& renames) {
	ColumnLayout layout = CapturedLayout();
	RenameColumns(layout, renames);
	m_columnDefs = SavedColumnDefs();
	// The default and the layout on entering the playlist get the same renames and lose the same deleted columns as the
	// shown layout, so a change the user made before this, not yet stored with the playlist, still counts as a change.
	if (std::optional<ColumnLayout>& defaults = m_defaultColumns.layout) {
		RenameColumns(*defaults, renames);
		defaults = WithKnownColumns(*defaults);
	}
	if (m_layoutOnEnter) {
		RenameColumns(*m_layoutOnEnter, renames);
		m_layoutOnEnter = WithKnownColumns(*m_layoutOnEnter);
	}
	// So do the columns kept for Ctrl+Z, or a renamed column would be dropped as unknown when they come back. A deleted
	// column is dropped then (RestoreColumnState makes the columns again, as the set differs).
	for (std::vector<ColumnState>* states : { &m_columnUndo, &m_columnRedo }) {
		for (ColumnState& state : *states) {
			RenameColumns(state.layout, renames);
			for (std::string& name : state.listNames) name = ColumnNameNow(name, renames);
		}
	}
	SetColumnLayout(layout);
}

const ColumnDef* PlaylistView::FindColumnDef(const std::string& name) const {
	for (const ColumnDef& def : m_columnDefs) {
		if (def.name == name) return &def;
	}
	return nullptr;
}

bool PlaylistView::IsColumnShown(const std::string& name) const {
	for (const ColumnLayout::Column& column : m_layout.columns) {
		if (column.name == name) return true;
	}
	return false;
}

// A column that is turned on unfolds from nothing, and one turned off folds away before it goes, while the others make
// room or take it: with the columns filling the panel, in their proportions; otherwise the columns beyond it slide.
void PlaylistView::ToggleColumn(const std::string& name) {
	if (!FindColumnDef(name)) return;
	FinishColumnWidthSlide();
	const bool animate = m_hWnd && GetColumnCount() == kFirstTrackColumn + m_layout.columns.size();
	ColumnState columnsBefore = CaptureColumnState();
	if (m_hWnd) SetFocus();
	if (!animate) {
		ApplyColumnToggle(name);
		RememberColumnState(columnsBefore);
		return;
	}
	const std::vector<size_t> onScreen = TrackColumnsOnScreen();
	std::vector<std::pair<std::string, int>> before;
	for (const size_t column : onScreen) before.emplace_back(m_layout.columns[column - kFirstTrackColumn].name, static_cast<int>(GetSubItemWidth(column)));
	const auto shown = std::find_if(before.begin(), before.end(), [&](const auto& column) { return column.first == name; });
	if (shown != before.end()) {
		// Folding: the column goes to nothing, then it is taken out.
		std::vector<int> from;
		std::vector<size_t> otherColumns;
		std::vector<float> weights;
		for (size_t index = 0; index < before.size(); ++index) {
			from.push_back(before[index].second);
			if (before[index].first == name) continue;
			otherColumns.push_back(onScreen[index]);
			weights.push_back(static_cast<float>(before[index].second));
		}
		std::vector<int> to;
		const int total = std::accumulate(from.begin(), from.end(), 0);
		const std::vector<int> others = m_autoSizeColumns ? FitTrackWidths(otherColumns, weights, total) : std::vector<int>();
		size_t other = 0;
		for (const auto& column : before) {
			if (column.first == name) to.push_back(0);
			else to.push_back(m_autoSizeColumns ? others[other++] : column.second);
		}
		SlideColumnWidths(onScreen, from, to, [this, name, columnsBefore] {
			ApplyColumnToggle(name);
			RememberColumnState(columnsBefore);
		});
		return;
	}
	// Unfolding: the column is put in, then grows from nothing while the others give it room.
	ApplyColumnToggle(name);
	if (!m_hWnd || GetColumnCount() != kFirstTrackColumn + m_layout.columns.size()) {
		RememberColumnState(columnsBefore);
		return;
	}
	const std::vector<size_t> after = TrackColumnsOnScreen();
	std::vector<int> from;
	std::vector<int> to;
	for (const size_t column : after) {
		const std::string& columnName = m_layout.columns[column - kFirstTrackColumn].name;
		const auto old = std::find_if(before.begin(), before.end(), [&](const auto& walk) { return walk.first == columnName; });
		to.push_back(static_cast<int>(GetSubItemWidth(column)));
		from.push_back(columnName == name || old == before.end() ? 0 : old->second);
	}
	// With the columns filling the panel the old widths fill it too; otherwise the others keep their widths anyway.
	if (m_autoSizeColumns && std::accumulate(from.begin(), from.end(), 0) != std::accumulate(to.begin(), to.end(), 0)) {
		RememberColumnState(columnsBefore);
		return;
	}
	SlideColumnWidths(after, from, to, [this, columnsBefore] {
		CaptureColumnWidths();
		RememberColumnState(columnsBefore);
	});
}

// A column that is turned on goes after the last track column with its default width,
// so a cover dragged to the right end stays there.
void PlaylistView::ApplyColumnToggle(const std::string& name) {
	const ColumnDef* def = FindColumnDef(name);
	if (!def) return;
	m_layout = CapturedLayout();
	auto& columns = m_layout.columns;
	const auto shown = std::find_if(columns.begin(), columns.end(), [&](const ColumnLayout::Column& column) { return column.name == name; });
	std::vector<bool> kept(columns.size(), true);
	const bool adding = shown == columns.end();
	if (adding) {
		columns.push_back({ name, def->width });
	} else {
		kept[static_cast<size_t>(shown - columns.begin())] = false;
		columns.erase(shown);
	}
	m_layout.places = PlacesAfterTrackChange(m_layout.places, kept, adding ? 1 : 0);
	if (m_hWnd) RebuildColumns();
}

// The panel's own layout, not the one a playlist with columns of its own shows now.
ColumnLayout PlaylistView::GetColumnLayout() {
	return m_defaultColumns.PanelLayout(CapturedLayout());
}

// The user reorders columns by dragging header titles, the cover and info columns too. The header control keeps
// that order apart from the column indices, so the copy lists the track columns as they appear on screen,
// and CaptureColumnWidths reads where the cover and info columns are.
// A width slide still running ends first: a column folding away is taken out then (ToggleColumn), so the copy holds
// the columns as they end up, and the slide's end does not later land on a layout put in place since.
ColumnLayout PlaylistView::CapturedLayout() {
	FinishColumnWidthSlide();
	CaptureColumnWidths();
	ColumnLayout layout = m_layout;
	if (!m_hWnd || GetColumnCount() != kFirstTrackColumn + m_layout.columns.size()) return layout;
	layout.columns.clear();
	for (const int listColumn : GetColumnOrderArray()) {
		if (listColumn >= static_cast<int>(kFirstTrackColumn)) layout.columns.push_back(m_layout.columns[listColumn - kFirstTrackColumn]);
	}
	return layout;
}

// The list control leaves room for the header by its size even while it is hidden, so a hidden header gives none.
CRect PlaylistView::GetClientRectHook() const {
	return m_settings.showColumnHeaders ? __super::GetClientRectHook() : CListControlImpl::GetClientRectHook();
}

// The layout without the names that have no column definition, so a layout saved with a column that no longer exists
// still loads. The cover and info columns stay beside the same track columns.
ColumnLayout PlaylistView::WithKnownColumns(ColumnLayout layout) const {
	auto& columns = layout.columns;
	std::vector<bool> kept;
	for (const ColumnLayout::Column& column : columns) kept.push_back(FindColumnDef(column.name) != nullptr);
	columns.erase(std::remove_if(columns.begin(), columns.end(), [this](const ColumnLayout::Column& column) { return !FindColumnDef(column.name); }), columns.end());
	// Normalized as the header will show them (RebuildColumns), so the result compares equal to the layout shown.
	layout.places = NormalizePlaces(columns.size(), PlacesAfterTrackChange(layout.places, kept, 0));
	return layout;
}

// A width slide still running ends on the columns it began on, before the new layout takes their place.
void PlaylistView::SetColumnLayout(const ColumnLayout& layout) {
	FinishColumnWidthSlide();
	m_layout = WithKnownColumns(layout);
	if (m_hWnd) RebuildColumns();
}

// While the window exists the header control owns the widths, because the user drags them there.
// While the columns fill the panel, their saved widths are the proportions, and the screen shows them
// rounded to the panel's width. Reading them back on every resize would let the rounding pile up.
void PlaylistView::CaptureColumnWidths() {
	if (!m_hWnd || GetColumnCount() != kFirstTrackColumn + m_layout.columns.size()) return;
	m_layout.places = PlacesFromOrder(GetColumnOrderArray());
	// Without groups the info column is hidden, and its width is kept for when groups come back. The cover column's
	// width is the album art's (CoverColumnWidthAt96Dpi).
	if (ShowsGroups() && m_blockLineCount > 0) m_layout.infoWidth = ColumnWidthAt96Dpi(kInfoColumn);
	if (!m_autoSizeColumns) SaveTrackColumnWeights();
}

// While the columns fill the panel, one without room for them keeps the saved widths (CanReadFittedWidths).
bool PlaylistView::CanReadTrackWidths() const {
	return !m_hWnd || !m_autoSizeColumns || CanReadFittedWidths(m_layout.columns.size(), TrackColumnRoom(), Scaled(kMinFitColumnWidth));
}

void PlaylistView::SaveTrackColumnWeights() {
	if (!CanReadTrackWidths()) return;
	for (size_t index = 0; index < m_layout.columns.size(); ++index) {
		m_layout.columns[index].width = ColumnWidthAt96Dpi(kFirstTrackColumn + index);
	}
}

void PlaylistView::SetAutoSizeColumns(bool on) {
	if (on == m_autoSizeColumns) return;
	// Either way the widths on screen are kept: as the proportions when it turns on, as they are when it turns off. In a
	// panel without room for the columns the saved widths are kept instead, and come on screen when it turns off.
	KeepScreenWidthsOfPlaylists();
	KeepScreenWidths();
	const bool onScreen = CanReadTrackWidths();
	const ColumnLayout kept = CapturedLayout();
	m_autoSizeColumns = on;
	if (on) FitTrackColumns();
	else if (!onScreen) SetColumnLayout(kept);
}

// The columns take their widths on screen (WithScreenWidths) as their saved widths. That is no change of the user's: a
// playlist that follows the panel's default columns goes on following them.
void PlaylistView::KeepScreenWidths() {
	const ColumnLayout before = CapturedLayout();
	m_layout = WithScreenWidths(m_layout);
	const ColumnLayout after = CapturedLayout();
	const auto fitted = [this](const ColumnLayout& layout) { return WithScreenWidths(layout); };
	TakeScreenWidths(m_defaultColumns.layout, before, after, fitted);
	TakeScreenWidths(m_layoutOnEnter, before, after, fitted);
}

// The same for the columns the playlists remember, at the widths this panel shows them with.
void PlaylistView::KeepScreenWidthsOfPlaylists() const {
	if (!m_hWnd || !m_autoSizeColumns) return;
	const t_size count = playlist_manager_v2::get()->get_playlist_count();
	for (t_size playlist = 0; playlist < count; ++playlist) {
		if (const std::optional<ColumnLayout> own = PlaylistColumns(playlist)) SetPlaylistColumns(playlist, WithScreenWidths(*own));
	}
}

// The layout with the widths its track columns have when this panel shows it. A column with no definition now, which the
// panel leaves out, keeps its saved width.
ColumnLayout PlaylistView::WithScreenWidths(const ColumnLayout& layout) const {
	if (!m_hWnd || !m_autoSizeColumns || GetColumnCount() < kFirstTrackColumn) return layout;
	const ColumnLayout known = WithKnownColumns(layout);
	std::vector<std::optional<int>> locked;
	for (const ColumnLayout::Column& column : known.columns) locked.push_back(LockedWidth(column));
	const int infoWidth = GetSubItemWidth(kInfoColumn) == 0 ? 0 : ScreenWidth(layout.infoWidth);
	const int available = GetClientRectHook().Width() - static_cast<int>(GetSubItemWidth(kCoverColumn)) - infoWidth;
	const ColumnLayout fitted = WithFittedWidths(known, locked, available, Scaled(kMinFitColumnWidth), m_dpi.cx);
	ColumnLayout result = layout;
	for (ColumnLayout::Column& column : result.columns) {
		for (const ColumnLayout::Column& shown : fitted.columns) {
			if (shown.name == column.name) column.width = shown.width;
		}
	}
	return result;
}

std::vector<size_t> PlaylistView::TrackColumnsOnScreen() const {
	std::vector<size_t> columns;
	for (const int listColumn : GetColumnOrderArray()) {
		if (listColumn >= static_cast<int>(kFirstTrackColumn)) columns.push_back(static_cast<size_t>(listColumn));
	}
	return columns;
}

int PlaylistView::TrackColumnRoom() const {
	return GetClientRectHook().Width() - static_cast<int>(GetSubItemWidth(kCoverColumn) + GetSubItemWidth(kInfoColumn));
}

// The space beside the cover and info columns goes to the track columns in proportion to their saved widths.
// A panel narrower than the cover and info columns leaves the track columns no width until it is widened again.
// Returns whether a width changed. Without updateView the caller updates the view.
bool PlaylistView::FitTrackColumns(bool updateView) {
	if (!m_autoSizeColumns || !m_hWnd || m_layout.columns.empty() || GetColumnCount() != kFirstTrackColumn + m_layout.columns.size()) return false;
	std::vector<size_t> columns;
	std::vector<float> weights;
	for (size_t index = 0; index < m_layout.columns.size(); ++index) {
		columns.push_back(kFirstTrackColumn + index);
		weights.push_back(m_layout.columns[index].width.value);
		// A saved width too narrow for whole stars or a whole heart is raised for good.
		const int whole = FixedContentWidth(kFirstTrackColumn + index);
		if (ScreenWidth(m_layout.columns[index].width) < whole) m_layout.columns[index].width = { whole * 96.f / static_cast<float>(m_dpi.cx) };
	}
	const std::vector<int> widths = FitTrackWidths(columns, weights, TrackColumnRoom());
	bool changed = false;
	{
		pfc::vartoggle_t<bool> fitting(m_fittingColumns, true);
		for (size_t index = 0; index < widths.size(); ++index) {
			if (static_cast<int>(GetSubItemWidth(kFirstTrackColumn + index)) == widths[index]) continue;
			ResizeColumn(kFirstTrackColumn + index, static_cast<t_uint32>(widths[index]), false);
			changed = true;
		}
	}
	if (changed && updateView) OnColumnsChanged();
	return changed;
}

void PlaylistView::RebuildColumns() {
	FinishColumnWidthSlide();
	// The star preview and the pop name their cell by column number, which may now belong to another column or to none.
	m_starHover.MoveTo(std::nullopt);
	m_pop.reset();
	ResetColumns(false);
	m_listColumns.clear();
	auto compiler = titleformat_compiler::get();

	AddColumnF("", ShowsCovers() ? CoverColumnWidthAt96Dpi().value : 0.f, HDF_LEFT, false);
	AddColumnF("", ShowsGroups() && m_blockLineCount > 0 ? m_layout.infoWidth.value : 0.f, HDF_LEFT, false);
	m_listColumns.resize(kFirstTrackColumn);
	for (const ColumnLayout::Column& column : m_layout.columns) {
		const ColumnDef* def = FindColumnDef(column.name);
		AddColumnF(ColumnTitle(*def).c_str(), column.width.value, HeaderFormat(def->alignment), false);
		ListColumn listColumn;
		listColumn.kind = def->kind;
		if (def->kind == ColumnKind::Rating) {
			compiler->compile_safe(listColumn.script, RatingReadPattern(GetRatingStorage()));
		} else if (def->kind == ColumnKind::Like) {
			compiler->compile_safe(listColumn.script, LikeReadPattern(GetLikeStorage()));
		} else if (def->kind == ColumnKind::Duration) {
			// The playing track shows the time played, or the time left after a click (OnDurationButtonDown).
			compiler->compile_safe(listColumn.script, "$if(%isplaying%,%playback_time% / %length%,%length%)");
			compiler->compile_safe(listColumn.countdownScript, "$if(%isplaying%,-%playback_time_remaining% / %length%,%length%)");
		} else {
			compiler->compile_safe(listColumn.script, WithColorMarks(def->pattern).c_str());
		}
		m_listColumns.push_back(listColumn);
	}
	// The columns were added in list order; the header shows the cover and info columns where the user put them.
	std::vector<int> order = ScreenOrder(m_layout.columns.size(), m_layout.places);
	m_layout.places = PlacesFromOrder(order);
	if (IsHeaderEnabled()) {
		GetHeaderCtrl().SetOrderArray(static_cast<int>(order.size()), order.data());
		ClearHeaderTitles();
		OnColumnsChanged();
	}
	FitTrackColumns();
	ReloadData();
}

// The columns a playlist remembers (SerializeColumnLayout), or nothing for one that keeps the panel's.
std::optional<ColumnLayout> PlaylistView::PlaylistColumns(t_size playlist) {
	pfc::array_t<t_uint8> data;
	if (!playlist_manager_v2::get()->playlist_get_property(playlist, guid_playlist_columns, data)) return std::nullopt;
	return ParseColumnLayout(std::string(reinterpret_cast<const char*>(data.get_ptr()), data.get_size()));
}

void PlaylistView::SetPlaylistColumns(t_size playlist, const ColumnLayout& layout) {
	const std::string text = SerializeColumnLayout(layout);
	pfc::array_t<t_uint8> data;
	data.set_data_fromptr(reinterpret_cast<const t_uint8*>(text.data()), text.size());
	playlist_manager_v2::get()->playlist_set_property(playlist, guid_playlist_columns, data);
}

// Columns per playlist (ViewSettings::columnsPerPlaylist): shows the playlist's own columns, or the panel's default
// (DefaultColumns) for a playlist without any. What the user changes from here on belongs to that playlist alone, and is
// stored with it when the panel leaves it (LeavePlaylistColumns).
void PlaylistView::EnterPlaylistColumns() {
	m_layoutOnEnter.reset();
	if (!m_settings.columnsPerPlaylist || !m_hWnd) return;
	auto playlists = playlist_manager_v5::get();
	const t_size playlist = playlists->get_active_playlist();
	if (playlist == pfc_infinite) return;
	m_defaultColumns.TurnOn(CapturedLayout());
	const std::optional<ColumnLayout> own = PlaylistColumns(playlist);
	const ColumnLayout wanted = own ? *own : *m_defaultColumns.layout;
	if (!SameColumnLayout(CapturedLayout(), wanted)) SetColumnLayout(wanted);
	m_columnsPlaylist = playlists->playlist_get_guid(playlist);
	m_layoutOnEnter = CapturedLayout();
}

// A change since the panel came to the playlist is stored with it. An untouched layout stores nothing, so a
// playlist only looked at goes on following the panel's columns.
void PlaylistView::LeavePlaylistColumns() {
	const std::optional<ColumnLayout> entered = std::exchange(m_layoutOnEnter, std::nullopt);
	if (!entered || !m_hWnd) return;
	const ColumnLayout now = CapturedLayout();
	if (SameColumnLayout(now, *entered)) return;
	const t_size playlist = playlist_manager_v5::get()->find_playlist_by_guid(m_columnsPlaylist);
	if (playlist != pfc_infinite) SetPlaylistColumns(playlist, now);
}

// After the panel took its settings, which may not be the saved ones. The setting turned on: the shown layout becomes the
// default, unless the panel still keeps one. Turned off: a pending change is stored, and the panel goes on with the
// columns it shows. They become its own when that is saved (DefaultColumns).
void PlaylistView::SyncColumnsPerPlaylist(bool savedOn) {
	const bool on = m_settings.columnsPerPlaylist;
	if (!on) LeavePlaylistColumns();
	const std::optional<ColumnLayout> back = m_defaultColumns.TakeSetting(on, savedOn);
	if (back && !SameColumnLayout(CapturedLayout(), *back)) SetColumnLayout(*back);
	if (on && !m_layoutOnEnter) EnterPlaylistColumns();
}

// Stored with the playlist, or changed since the panel came to it and to be stored when it leaves.
bool PlaylistView::HasOwnColumns() {
	if (!m_layoutOnEnter) return false;
	const t_size playlist = playlist_manager_v5::get()->find_playlist_by_guid(m_columnsPlaylist);
	if (playlist != pfc_infinite && playlist_manager_v2::get()->playlist_have_property(playlist, guid_playlist_columns)) return true;
	return !SameColumnLayout(CapturedLayout(), *m_layoutOnEnter);
}

bool PlaylistView::ShowsDefaultColumns() {
	return !m_layoutOnEnter || !m_defaultColumns.layout || SameColumnLayout(CapturedLayout(), *m_defaultColumns.layout);
}

void PlaylistView::UseDefaultColumns() {
	if (!m_layoutOnEnter || !m_defaultColumns.layout) return;
	ForgetPlaylistColumns();
	for (PlaylistView* view : LiveViews()) view->ShowDefaultColumns();
}

// The playlist's own columns are gone, so every panel shows its own default. A panel left as it was would go on showing
// the old ones, and could store them again as it leaves the playlist.
void PlaylistView::ShowDefaultColumns() {
	if (!m_layoutOnEnter || !m_defaultColumns.layout) return;
	if (!SameColumnLayout(CapturedLayout(), *m_defaultColumns.layout)) SetColumnLayout(*m_defaultColumns.layout);
	m_layoutOnEnter = CapturedLayout();
}

void PlaylistView::SetColumnsAsDefault() {
	if (!m_layoutOnEnter) return;
	m_defaultColumns.layout = CapturedLayout();
	ForgetPlaylistColumns();
	for (PlaylistView* view : LiveViews()) view->ShowDefaultColumns();
}

void PlaylistView::ForgetPlaylistColumns() {
	const t_size playlist = playlist_manager_v5::get()->find_playlist_by_guid(m_columnsPlaylist);
	if (playlist != pfc_infinite) playlist_manager_v2::get()->playlist_remove_property(playlist, guid_playlist_columns);
}
