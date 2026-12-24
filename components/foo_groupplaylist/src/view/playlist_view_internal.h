#pragma once

// Shared by the playlist_view*.cpp files, which together define PlaylistView. Not for other folders.

#include <libPPUI/IDataObjectUtils.h>
#include <libPPUI/PaintUtils.h>
#include <shlobj.h>
#include <uxtheme.h>
#include <vssym32.h>

#include <chrono>
#include <cmath>
#include <numeric>
#include <utility>

#pragma comment(lib, "uxtheme.lib")

#include "columns/column_fit.h"
#include "columns/column_store.h"
#include "view/cover_line_name.h"
#include "view/header_line.h"
#include "view/panels.h"
#include "view/playlist_lock.h"
#include "view/playlist_view.h"
#include "settings/preferences_pages.h"
#include "groups/preset_store.h"
#include "ratings/rating_cell.h"
#include "ratings/rating_store.h"
#include "text/text_parts.h"
#include "text/text_rendering.h"
#include "language/ui_language.h"
#include "settings/view_settings_fields.h"

namespace {

// The narrowest a track column gets from a drag while the columns fill the panel (96 DPI pixels).
constexpr int kMinFitColumnWidth = 16;

std::wstring_view View(const pfc::stringcvt::string_os_from_utf8& text) {
	return std::wstring_view(text.get_ptr(), text.length());
}

// Draws with draw on a copy of what is under rect, then lays that over at the given opacity, so what is under it shows
// through. draw gets a DC with the same coordinates, font and colours as dc, clipped to rect. rect is only the part
// being painted: a lifted cover column is as tall as its whole group, which can be far more than the screen.
template <typename Draw>
void DrawSeeThrough(CDCHandle dc, const CRect& rect, BYTE opacity, Draw&& draw) {
	CDC memory;
	memory.CreateCompatibleDC(dc);
	CBitmap bitmap;
	if (memory) bitmap.CreateCompatibleBitmap(dc, rect.Width(), rect.Height());
	if (!memory || !bitmap) {
		draw(dc);
		return;
	}
	{
		SelectObjectScope bitmapScope(memory, bitmap);
		memory.SetViewportOrg(-rect.left, -rect.top);
		memory.BitBlt(rect.left, rect.top, rect.Width(), rect.Height(), dc, rect.left, rect.top, SRCCOPY);
		memory.IntersectClipRect(rect);
		SelectObjectScope fontScope(memory, dc.GetCurrentFont());
		memory.SetTextColor(dc.GetTextColor());
		memory.SetBkColor(dc.GetBkColor());
		memory.SetBkMode(dc.GetBkMode());
		draw(CDCHandle(memory));
		memory.SetViewportOrg(0, 0);
		const BLENDFUNCTION blend = { AC_SRC_OVER, 0, opacity, 0 };
		dc.AlphaBlend(rect.left, rect.top, rect.Width(), rect.Height(), memory, 0, 0, rect.Width(), rect.Height(), blend);
	}
}

// How much of the lifted column covers what is under it, out of 255.
constexpr BYTE kLiftedColumnOpacity = 180;

// The space above a group header and between the blocks of a group, in pixels at 96 DPI.
constexpr int kBlockGap = 12;

// The animations that are always on (effects.h): track column widths slide to a fit or as a column is shown or hidden,
// a cover that finishes loading fades in, and a clicked heart or star grows by a third and goes back.
constexpr double kCoverFadeMs = 150;
constexpr double kWidthSlideMs = 120;
constexpr double kPopMs = 180;
constexpr double kPopAmount = 0.3;

// Properties kept with each playlist, so they follow the playlist across restarts.
constexpr GUID guid_playlist_preset = { 0x41e6b601, 0x93da, 0x4c7d, { 0xa9, 0xa8, 0x22, 0x31, 0xb2, 0x2b, 0x3b, 0x7f } };
constexpr GUID guid_playlist_scroll = { 0x3a4e2d8c, 0x430b, 0x4a2d, { 0xa1, 0xdc, 0xb8, 0xc2, 0x23, 0xe8, 0xd6, 0x11 } };
constexpr GUID guid_playlist_columns = { 0x8d3f1b62, 0x5e47, 0x4c0a, { 0xb9, 0x21, 0x6a, 0xe4, 0x0c, 0x97, 0x3d, 0x58 } };

} // namespace

// Every panel that exists, so a change to what they share reaches all of them. Inline, not in the anonymous namespace,
// so every file uses this one list.
inline std::vector<PlaylistView*>& LiveViews() {
	static std::vector<PlaylistView*> views;
	return views;
}

// The drag a panel started and the tracks it carries, from its start until a panel takes the drop or it ends elsewhere,
// so whichever panel it is over knows it (PlaylistView::DropHere). None after that: the view moving under the pointer no
// longer changes where a release goes. Windows runs one drag at a time, and one from another foobar2000 is not here.
struct PanelDrag {
	Drag drag;
	metadb_handle_list tracks;
};
inline std::optional<PanelDrag>& RunningPanelDrag() {
	static std::optional<PanelDrag> running;
	return running;
}

// True when the panel or one of its child windows is what shows at a point of the screen, not a window on top of it.
inline bool ShowsAt(HWND panel, CPoint screenPoint) {
	const HWND under = WindowFromPoint(screenPoint);
	return under != NULL && (under == panel || IsChild(panel, under));
}

// The Groups page's choices not applied yet (ShowGroupsPageChoices), one list for every panel, so a panel made or
// switched to another playlist while the page is open takes its choice from here.
inline std::vector<ChoicePreview>& GroupsPageChoices() {
	static std::vector<ChoicePreview> choices;
	return choices;
}

// The playlist property holds the preset name, or kUngroupedPresetMark for "None". None when nothing was picked.
std::optional<std::string> PickedPreset(t_size playlist);

// Draws with draw at scale times its size around the middle of rect, through a world transform, for a heart or star
// that pops.
template <typename Draw>
static void DrawScaled(CDCHandle dc, const CRect& rect, double scale, Draw&& draw) {
	if (scale == 1) {
		draw();
		return;
	}
	const int mode = ::SetGraphicsMode(dc, GM_ADVANCED);
	XFORM saved = {};
	GetWorldTransform(dc, &saved);
	const FLOAT middleX = (rect.left + rect.right) / 2.f;
	const FLOAT middleY = (rect.top + rect.bottom) / 2.f;
	const FLOAT factor = static_cast<FLOAT>(scale);
	const XFORM grow = { factor, 0, 0, factor, middleX - factor * middleX, middleY - factor * middleY };
	ModifyWorldTransform(dc, &grow, MWT_LEFTMULTIPLY);
	draw();
	SetWorldTransform(dc, &saved);
	::SetGraphicsMode(dc, mode);
}
