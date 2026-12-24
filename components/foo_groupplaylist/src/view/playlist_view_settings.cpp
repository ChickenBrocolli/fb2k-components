#include "stdafx.h"

#include "view/playlist_view_internal.h"

void PlaylistView::SetHostFont(HFONT font) {
	m_hostFont = font;
	ApplyFonts();
}

void PlaylistView::ApplyFonts() {
	if (!m_trackFont.IsNull()) m_trackFont.DeleteObject();
	if (!m_headerFont.IsNull()) m_headerFont.DeleteObject();
	const LOGFONTW trackFont = FontAtDpi(m_settings.trackFont, m_dpi.cy);
	const LOGFONTW headerFont = FontAtDpi(m_settings.headerFont, m_dpi.cy);
	if (m_settings.customTrackFont) m_trackFont.CreateFontIndirect(&trackFont);
	if (m_settings.customHeaderFont) m_headerFont.CreateFontIndirect(&headerFont);
	const HFONT track = m_trackFont ? static_cast<HFONT>(m_trackFont) : m_hostFont;
	if (m_hWnd && track) SetFont(track);

	if (!m_playingFont.IsNull()) m_playingFont.DeleteObject();
	LOGFONTW bold = {};
	if (track && ::GetObjectW(track, sizeof(bold), &bold)) {
		bold.lfWeight = FW_BOLD;
		m_playingFont.CreateFontIndirect(&bold);
	}
}

bool PlaylistView::ReadFonts(LOGFONTW& track, LOGFONTW& header) const {
	const HFONT trackFont = m_trackFont ? static_cast<HFONT>(m_trackFont) : m_hostFont;
	return trackFont && ::GetObjectW(trackFont, sizeof(track), &track) && ::GetObjectW(HeaderFont(), sizeof(header), &header);
}

void PlaylistView::TakeViewSettings(const ViewSettings& settings, PreviewChange change, bool columnsPerPlaylistSaved) {
	// A panel showing the Preferences page's other unapplied edits still needs them laid out.
	ViewSettings withOldCover = settings;
	withOldCover.coverSize = m_settings.coverSize;
	const bool onlyCoverSize = change == PreviewChange::CoverSizeOnly && SameViewSettings(withOldCover, m_settings);
	const OldRightEnds oldEnds = OldRightEndsOf(m_settings);
	const OldRightEnds newEnds = OldRightEndsOf(settings);
	const bool perPlaylistChanged = m_settings.presetPerPlaylist != settings.presetPerPlaylist;
	m_settings = settings;
	// Presets from an older version, which hold no right ends, follow the track summary setting (LoadPresets).
	if (oldEnds.header != newEnds.header || oldEnds.labels != newEnds.labels) {
		ReloadPresets({});
		LoadInfoLines();
	}
	// Without a preset per playlist every playlist shows the default; with it, again what was picked for it.
	if (perPlaylistChanged) ApplyPlaylistPreset();
	if (!m_settings.smoothScroll) StopSmoothScroll();
	SyncColumnsPerPlaylist(columnsPerPlaylistSaved);
	if (!m_hWnd) return;
	if (onlyCoverSize) {
		ShowCoverSize();
		return;
	}
	m_layout = CapturedLayout();
	ApplyFonts();
	ApplyHeaderDragging();
	ListHandleResize();
	RebuildColumns();
	OnPlaylistContentChanged();
	Invalidate();
}

// A new cover size changes the cover column's width and the blocks' heights and nothing else. Building the columns
// and the groups again, as for other settings, would let the columns add up wider than the panel for a moment:
// the horizontal scroll bar would come and go, and Windows would clear the panel to white each time.
void PlaylistView::ShowCoverSize() {
	const TopRow top = CurrentTopRow();
	m_layout = CapturedLayout();
	if (ShowsCovers()) {
		CHeaderCtrl headerCtrl = GetHeaderCtrl();
		headerCtrl.SetRedraw(FALSE);
		{
			pfc::vartoggle_t<bool> fitting(m_fittingColumns, true);
			ResizeColumn(kCoverColumn, static_cast<t_uint32>(ScreenWidth(CoverColumnWidthAt96Dpi())), false);
		}
		FitTrackColumns(false);
		headerCtrl.SetRedraw(TRUE);
		headerCtrl.Invalidate();
	}
	ResizeBlocks(top);
}

void PlaylistView::RebuildShownColumns() {
	if (!m_hWnd) return;
	// The widths and places the user dragged stay.
	m_layout = CapturedLayout();
	RebuildColumns();
}
