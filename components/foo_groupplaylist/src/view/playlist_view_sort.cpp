#include "stdafx.h"

#include "view/playlist_view_internal.h"

// Sorts the whole active playlist, from the largest value down when descending. Ctrl+Z undoes it.
void PlaylistView::SortPlaylist(const char* pattern, bool descending) {
	if (!ActivePlaylistAllows(playlist_lock::filter_reorder)) return;
	m_sorting = true;
	m_playlists->activeplaylist_undo_backup();
	if (descending) {
		// The SDK's sort keeps tracks with the same value in their playlist order in either direction.
		metadb_handle_list tracks;
		m_playlists->activeplaylist_get_all_items(tracks);
		titleformat_object::ptr script;
		titleformat_compiler::get()->compile_safe(script, pattern);
		std::vector<t_size> order(tracks.get_count());
		metadb_handle_list_helper::sort_by_format_get_order(tracks, order.data(), script, nullptr, -1);
		m_playlists->activeplaylist_reorder_items(order.data(), order.size());
	} else {
		m_playlists->activeplaylist_sort_by_format(pattern, false);
	}
	m_sorting = false;
}

GUID PlaylistView::ActivePlaylistGuid() const {
	auto playlists = playlist_manager_v5::get();
	const t_size playlist = playlists->get_active_playlist();
	return playlist == pfc_infinite ? pfc::guid_null : playlists->playlist_get_guid(playlist);
}

std::string PlaylistView::ActivePlaylistKey() const {
	const GUID playlist = ActivePlaylistGuid();
	return playlist == pfc::guid_null ? std::string() : std::string(pfc::print_guid(playlist).c_str());
}

const char* PlaylistView::SortPattern(const ColumnDef& def) {
	switch (def.kind) {
	case ColumnKind::Rating: return RatingReadPattern(GetRatingStorage());
	case ColumnKind::Like: return LikeReadPattern(GetLikeStorage());
	default: return def.pattern.c_str();
	}
}

// A click on a track column header sorts the playlist by that column. A second click on the same
// column reverses the order. A click on the header above the covers puts the playlist back in the order of the preset
// shown.
void PlaylistView::OnColumnHeaderClick(t_size listColumn) {
	// The header reports a drag the panel took over as a click when the button comes up (OnHeaderBeginDrag).
	if (m_headerDrag != HeaderDrag::None) return;
	// A playlist that keeps its order shows no arrow either, as nothing was sorted.
	if (!ActivePlaylistAllows(playlist_lock::filter_reorder)) return;
	if (listColumn == kCoverColumn) {
		SortByActivePreset();
		return;
	}
	if (!m_settings.sortOnHeaderClick || listColumn < kFirstTrackColumn) return;
	const size_t position = listColumn - kFirstTrackColumn;
	if (position >= m_layout.columns.size()) return;
	const ColumnDef* def = FindColumnDef(m_layout.columns[position].name);
	if (!def) return;
	const bool descending = m_headerSort.Click(def->name, ActivePlaylistGuid());
	SortPlaylist(SortPattern(*def), descending);
	// The arrow shows which way the click sorted, then goes: the playlist is not kept sorted, so a lasting arrow would mislead.
	// A click while it fades shows it in full again.
	HideSortIndicator();
	m_sortArrow = { listColumn, !descending };
	SetSortIndicator(listColumn, !descending);
	SetTimer(kSortIndicatorTimer, kSortArrowShownMs);
}

// Windows' arrow goes and the panel draws the same arrow fading in its place, a frame at a time (OnEffectFrame).
LRESULT PlaylistView::OnSortIndicatorTimer(UINT, WPARAM timer, LPARAM, BOOL& handled) {
	if (timer != kSortIndicatorTimer) {
		handled = FALSE;
		return 0;
	}
	KillTimer(kSortIndicatorTimer);
	if (!IsHeaderEnabled()) return 0;
	ClearSortIndicator();
	m_sortArrowFadeStart = NowMs();
	InvalidateSortArrow();
	StartEffectClock();
	return 0;
}

void PlaylistView::HideSortIndicator() {
	if (!m_hWnd) return;
	KillTimer(kSortIndicatorTimer);
	if (m_sortArrowFadeStart) {
		InvalidateSortArrow();
		m_sortArrowFadeStart.reset();
	}
	if (IsHeaderEnabled()) ClearSortIndicator();
}

void PlaylistView::InvalidateSortArrow() {
	if (!IsHeaderEnabled()) return;
	CHeaderCtrl header = GetHeaderCtrl();
	CRect rect;
	if (header.GetItemRect(static_cast<int>(m_sortArrow.column), rect)) header.InvalidateRect(rect, FALSE);
}

// Where and how the header's theme draws its sort arrow: across the top of the item, in the middle. Without a theme the
// arrow sits beside the title and is simply gone after the time the themed one takes to fade.
void PlaylistView::DrawFadingSortArrow(CDCHandle dc, size_t column, const CRect& itemRect) {
	if (!m_sortArrowFadeStart || column != m_sortArrow.column) return;
	const double faded = (NowMs() - *m_sortArrowFadeStart) / kSortArrowFadeMs;
	if (faded >= 1) return;
	const HTHEME theme = OpenThemeData(GetHeaderCtrl(), L"Header");
	if (!theme) return;
	const int state = m_sortArrow.up ? HSAS_SORTEDUP : HSAS_SORTEDDOWN;
	SIZE size = {};
	GetThemePartSize(theme, dc, HP_HEADERSORTARROW, state, nullptr, TS_TRUE, &size);
	const int left = itemRect.left + (itemRect.Width() - size.cx) / 2;
	const CRect arrow(left, itemRect.top, left + size.cx, itemRect.top + size.cy);
	const BYTE opacity = static_cast<BYTE>(255 * (1 - (std::max)(0.0, faded)));
	DrawSeeThrough(dc, arrow, opacity, [&](CDCHandle target) { DrawThemeBackground(theme, target, HP_HEADERSORTARROW, state, arrow, nullptr); });
	CloseThemeData(theme);
}

// The playlist is no longer in the order of the last header click, so its arrow goes too.
void PlaylistView::ForgetHeaderSort() {
	m_headerSort.Forget();
	HideSortIndicator();
}
