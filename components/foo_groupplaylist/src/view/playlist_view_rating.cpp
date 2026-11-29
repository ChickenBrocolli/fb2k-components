#include "stdafx.h"

#include "view/playlist_view_internal.h"

bool PlaylistView::IsRatingColumn(size_t subItem) const {
	return subItem < m_listColumns.size() && m_listColumns[subItem].kind == ColumnKind::Rating;
}

bool PlaylistView::IsLikeColumn(size_t subItem) const {
	return subItem < m_listColumns.size() && m_listColumns[subItem].kind == ColumnKind::Like;
}

int PlaylistView::RatingOf(size_t item, size_t subItem) const {
	pfc::string8 value;
	GetSubItemText(item, subItem, value);
	return ParseRating(value.c_str());
}

// Tied to the row height so the stars grow with the font.
int PlaylistView::StarSlotWidth() const {
	return GetItemHeight() * 7 / 9;
}

// The stars come from the icon font Windows 11 apps draw theirs with (Segoe Fluent Icons), or its Windows 10
// forerunner (Segoe MDL2 Assets): a filled star and an outline star made as a pair. Without either, the row font's
// star characters stand in. The font follows the star slot, so it is made again when the row height changes.
void PlaylistView::UpdateStarFont() {
	const int height = StarSlotWidth() * 4 / 5;
	// Looked up once per size, also when neither icon font is installed.
	if (height == m_starFontHeight) return;
	if (m_starFont) m_starFont.DeleteObject();
	m_starFontHeight = height;
	m_starFontIsIcons = false;
	CWindowDC screen(NULL);
	for (const wchar_t* face : { L"Segoe Fluent Icons", L"Segoe MDL2 Assets" }) {
		LOGFONTW font = {};
		font.lfHeight = -height;
		font.lfCharSet = DEFAULT_CHARSET;
		// Grey smoothing: ClearType's coloured fringes show on a small coloured shape.
		font.lfQuality = ANTIALIASED_QUALITY;
		wcsncpy_s(font.lfFaceName, face, _TRUNCATE);
		CFont candidate;
		if (!candidate.CreateFontIndirect(&font)) continue;
		// Windows hands back another font when the face is missing; the name it picked tells.
		SelectObjectScope scope(screen.m_hDC, static_cast<HFONT>(candidate));
		wchar_t picked[LF_FACESIZE] = {};
		::GetTextFaceW(screen, LF_FACESIZE, picked);
		if (_wcsicmp(picked, face) != 0) continue;
		m_starFont.Attach(candidate.Detach());
		m_starFontIsIcons = true;
		return;
	}
}

// About as pale as a heart in the star colour under the pointer (25% toward the background), out of 255.
constexpr BYTE kLikedEmojiHoverOpacity = 190;

// One heart, in the middle of the cell, on or off: filled when the track is liked (in the heart colour, or as the colour
// emoji), an outline fading toward the background when not. A click turns it over. Under the pointer an outline heart
// shows the like a click would give, filled in a paler colour as the stars preview a rating, and a filled heart turns
// a little paler.
void PlaylistView::RenderLikeCell(size_t item, size_t subItem, const CRect& subItemRect, CDCHandle dc) {
	const bool liked = RatingOf(item, subItem) > 0;
	const std::optional<StarPosition>& hover = m_starHover.Position();
	const bool hovered = hover && hover->item == item && hover->subItem == subItem;
	const bool filled = liked || hovered;
	CRect rowRect(subItemRect.left, subItemRect.top, subItemRect.right, subItemRect.top + GetItemHeight());
	DCStateScope state(dc);
	dc.SetBkMode(TRANSPARENT);
	dc.IntersectClipRect(subItemRect);
	// The emoji heart is drawn in the row font, through the painter that shows colour emoji.
	const double scale = PopScaleOf(item, subItem, 0);
	if (liked && m_settings.likeStyle == LikeStyle::Emoji) {
		const auto drawEmoji = [&](CDCHandle target) {
			DrawScaled(target, rowRect, scale, [&] { m_text.Draw(target, L"\x2764\xFE0F", rowRect, TextPainter::Align::Center, false); });
		};
		// The emoji has its own colours, so under the pointer the row shows through it instead, which turns it paler.
		if (hovered) DrawSeeThrough(dc, rowRect, kLikedEmojiHoverOpacity, drawEmoji);
		else drawEmoji(dc);
		return;
	}
	UpdateStarFont();
	if (m_starFontIsIcons) dc.SelectFont(m_starFont);
	// Segoe Fluent Icons and Segoe MDL2 Assets: HeartFill and Heart. Without them, the row font's heart characters.
	const wchar_t* const glyph = filled ? (m_starFontIsIcons ? L"\xEB52" : L"\x2665") : (m_starFontIsIcons ? L"\xEB51" : L"\x2661");
	const COLORREF background = GetSysColorHook(colorBackground);
	COLORREF color = PaintUtils::BlendColor(dc.GetTextColor(), background, 55);
	// With the emoji, the preview is a paler red, the colour of the emoji heart a click would give.
	const COLORREF fill = m_settings.likeStyle == LikeStyle::Emoji ? static_cast<COLORREF>(kHeartRedColor) : LikeFillColor();
	if (filled) color = PaintUtils::BlendColor(fill, background, !hovered ? 0 : liked ? 25 : 45);
	dc.SetTextColor(color);
	DrawScaled(dc, rowRect, scale, [&] { dc.DrawText(glyph, 1, rowRect, DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_CENTER); });
}

COLORREF PlaylistView::LikeFillColor() const {
	return m_settings.customLikeColor ? m_settings.likeColor : StarFillColor();
}

// The stars and the heart sit in the track row, below any subgroup labels the row carries. On the heart, the
// position holds the like a click would give: 1 to like, 0 to unlike.
std::optional<StarPosition> PlaylistView::StarAtPoint(CPoint clientPoint) const {
	if (IsOnPinnedHeader(clientPoint)) return std::nullopt;
	size_t item = 0;
	size_t subItem = 0;
	if (!GetItemAtPointAbsEx(PointClientToAbs(clientPoint), item, subItem)) return std::nullopt;
	if (!IsRatingColumn(subItem) && !IsLikeColumn(subItem)) return std::nullopt;
	const CRect cell = GetSubItemRect(item, subItem);
	const int rowTop = cell.top + LabelLinesAbove(item) * GetItemHeight();
	if (clientPoint.y < rowTop || clientPoint.y >= rowTop + GetItemHeight()) return std::nullopt;
	if (IsLikeColumn(subItem)) return StarPosition{ item, subItem, RatingOf(item, subItem) > 0 ? 0 : 1 };
	const int slot = StarSlotWidth();
	const std::optional<int> rating = RatingAtOffset(clientPoint.x - cell.left, RatingGapWidth(slot, static_cast<int>(GetColumnSpacing())), slot);
	if (!rating) return std::nullopt;
	return StarPosition{ item, subItem, *rating };
}

void PlaylistView::InvalidateStarCell(const std::optional<StarPosition>& at) {
	if (m_hWnd && at && at->item < GetItemCount()) InvalidateRect(GetSubItemRect(at->item, at->subItem));
}

void PlaylistView::MoveStarHover(const std::optional<StarPosition>& at) {
	const std::optional<StarPosition> before = m_starHover.Position();
	if (!m_starHover.MoveTo(at)) return;
	InvalidateStarCell(before);
	InvalidateStarCell(at);
}

// The preview follows the pointer while no button is held. A held button means a drag, and the
// wheel moves the rows under a pointer that stays put, so both end the preview.
// Every message goes on to the list control, which uses the same messages for its own work.
LRESULT PlaylistView::OnStarMouseMove(UINT message, WPARAM buttons, LPARAM position, BOOL& handled) {
	handled = FALSE;
	const WPARAM anyButton = MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 | MK_XBUTTON2;
	if (message != WM_MOUSEMOVE || (buttons & anyButton) != 0) {
		MoveStarHover(std::nullopt);
		return 0;
	}
	const std::optional<StarPosition> at = StarAtPoint(CPoint(position));
	if (at && !m_starHover.Position()) {
		TRACKMOUSEEVENT leave = { sizeof(leave), TME_LEAVE, m_hWnd, 0 };
		TrackMouseEvent(&leave);
	}
	MoveStarHover(at);
	return 0;
}

// A click on a star, or on the gap before the first star, rates the track (RatingAfterClick) and goes no further, so it neither changes the selection
// nor starts a drag. The second press of a double click is dropped, because passed on it would start playback.
LRESULT PlaylistView::OnStarButtonDown(UINT message, WPARAM, LPARAM position, BOOL& handled) {
	const std::optional<StarPosition> hit = StarAtPoint(CPoint(position));
	if (!hit) {
		handled = FALSE;
		return 0;
	}
	SetFocus();
	if (message == WM_LBUTTONDOWN) {
		if (IsLikeColumn(hit->subItem)) {
			WriteLikeOf(hit->item, hit->rating != 0);
			if (hit->rating != 0) StartPop(hit->item, hit->subItem, 0);
		} else {
			const int rating = RatingAfterClick(hit->rating, RatingOf(hit->item, hit->subItem));
			WriteRatingOf(hit->item, rating);
			if (rating > 0) StartPop(hit->item, hit->subItem, rating);
		}
		// The cell now shows the new value; the pointer previews the next click only after it moves.
		MoveStarHover(std::nullopt);
	}
	return 0;
}

// A heart turned on, or the star clicked, grows a little and goes back (PopScale).
void PlaylistView::StartPop(size_t item, size_t subItem, int star) {
	m_pop = Pop{ item, subItem, star, NowMs() };
	StartEffectClock();
}

// How large to draw a star (1 to 5) or the heart (0) of a cell in this frame.
double PlaylistView::PopScaleOf(size_t item, size_t subItem, int star) const {
	if (!m_pop || m_pop->item != item || m_pop->subItem != subItem || m_pop->star != star) return 1;
	return PopScale(m_pop->startMs, NowMs(), kPopMs, kPopAmount);
}

void PlaylistView::WriteLikeOf(size_t item, bool liked) {
	metadb_handle_ptr track;
	if (!m_playlists->activeplaylist_get_item_handle(track, item)) return;
	metadb_handle_list tracks;
	tracks.add_item(track);
	WriteLikes(tracks, liked, GetLikeStorage());
}

// The playlist reports the change when the write is done, and the row repaints then.
void PlaylistView::WriteRatingOf(size_t item, int rating) {
	metadb_handle_ptr track;
	if (!m_playlists->activeplaylist_get_item_handle(track, item)) return;
	WriteRating(track, rating, GetRatingStorage());
}
