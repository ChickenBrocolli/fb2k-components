#include "stdafx.h"

#include "view/playlist_view_internal.h"

void PlaylistView::SetHostFont(HFONT font) {
	m_hostFont = font;
	ApplyFonts();
}

void PlaylistView::ApplyFonts() {
	m_trackFont.DeleteObject();
	m_headerFont.DeleteObject();
	const LOGFONTW trackFont = FontAtDpi(m_settings.trackFont, m_dpi.cy);
	const LOGFONTW headerFont = FontAtDpi(m_settings.headerFont, m_dpi.cy);
	if (m_settings.customTrackFont) m_trackFont.CreateFontIndirect(&trackFont);
	if (m_settings.customHeaderFont) m_headerFont.CreateFontIndirect(&headerFont);
	const HFONT track = m_trackFont ? static_cast<HFONT>(m_trackFont) : m_hostFont;
	if (m_hWnd && track) SetFont(track);

	m_playingFont.DeleteObject();
	LOGFONTW bold = {};
	if (track && ::GetObjectW(track, sizeof(bold), &bold)) {
		bold.lfWeight = FW_BOLD;
		m_playingFont.CreateFontIndirect(&bold);
	}
}

// The cover column is sized to fit the cover, so a new cover size also sets that column's width.
// An open Preferences page takes what a panel changed (PanelSettingsChanged), so its Apply keeps it,
// and the panels go on showing the page's unapplied edits on top of the new settings.
void PlaylistView::ApplyViewSettings(const ViewSettings& settings) {
	SaveViewSettings(settings);
	PanelSettingsChanged();
	ShowPreferencesPreview();
}

// A drag of the cover column or Ctrl with the wheel changes the cover size and nothing else.
void PlaylistView::ApplyCoverSize(int size) {
	ViewSettings settings = LoadViewSettings();
	settings.coverSize = size;
	SaveViewSettings(settings);
	PanelSettingsChanged();
	ShowPreferencesPreview(PreviewChange::CoverSizeOnly);
}

void PlaylistView::ShowViewSettings(const ViewSettings& settings, PreviewChange change) {
	for (PlaylistView* view : LiveViews()) {
		// A panel showing the Preferences page's other unapplied edits still needs them laid out.
		ViewSettings withOldCover = settings;
		withOldCover.coverSize = view->m_settings.coverSize;
		const bool onlyCoverSize = change == PreviewChange::CoverSizeOnly && SameViewSettings(withOldCover, view->m_settings);
		view->m_settings = settings;
		if (!view->m_settings.smoothScroll) view->StopSmoothScroll();
		if (!view->m_hWnd) continue;
		if (onlyCoverSize) {
			view->ShowCoverSize();
			continue;
		}
		view->SyncColumnsPerPlaylist();
		view->m_layout = view->CapturedLayout();
		view->m_layout.coverWidth = { static_cast<float>(CoverColumnWidth(view->m_settings.coverSize)) };
		view->ApplyFonts();
		view->ApplyHeaderDragging();
		view->ListHandleResize();
		view->RebuildColumns();
		view->OnPlaylistContentChanged();
		view->Invalidate();
	}
}

// A new cover size changes the cover column's width and the blocks' heights and nothing else. Building the columns
// and the groups again, as for other settings, would let the columns add up wider than the panel for a moment:
// the horizontal scroll bar would come and go, and Windows would clear the panel to white each time.
void PlaylistView::ShowCoverSize() {
	const TopRow top = CurrentTopRow();
	m_layout = CapturedLayout();
	m_layout.coverWidth = { static_cast<float>(CoverColumnWidth(m_settings.coverSize)) };
	if (!m_ungrouped) {
		CHeaderCtrl headerCtrl = GetHeaderCtrl();
		headerCtrl.SetRedraw(FALSE);
		{
			pfc::vartoggle_t<bool> fitting(m_fittingColumns, true);
			ResizeColumn(kCoverColumn, static_cast<t_uint32>(ScreenWidth(m_layout.coverWidth)), false);
		}
		FitTrackColumns(false);
		headerCtrl.SetRedraw(TRUE);
		headerCtrl.Invalidate();
	}
	ResizeBlocks(top);
}

void PlaylistView::ApplyRatingStorage(RatingStorage ratings, LikeStorage likes) {
	SetStorageChoices(ratings, likes);
	for (PlaylistView* view : LiveViews()) {
		if (!view->m_hWnd) continue;
		// The widths and places the user dragged stay.
		view->m_layout = view->CapturedLayout();
		view->RebuildColumns();
	}
}
