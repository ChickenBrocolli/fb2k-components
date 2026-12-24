#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <libPPUI/CListControlWithSelection.h>

#include "columns/column_def.h"
#include "columns/column_drag.h"
#include "columns/playlist_columns.h"
#include "view/cover_cache.h"
#include "view/header_line.h"
#include "view/header_line_fonts.h"
#include "view/panel_drop.h"
#include "view/panel_parts.h"
#include "view/pinned_scroll.h"
#include "common/effects.h"
#include "controls/foreground_watch.h"
#include "groups/cover_line_looks.h"
#include "groups/group_model.h"
#include "groups/group_preset.h"
#include "groups/group_keys.h"
#include "columns/header_sort.h"
#include "groups/cover_lines.h"
#include "groups/group_values.h"
#include "groups/info_lines.h"
#include "groups/preset_draft.h"
#include "ratings/rating_cell.h"
#include "scrolling/drop_scroll.h"
#include "scrolling/smooth_scroll.h"
#include "text/text_painter.h"
#include "settings/view_settings.h"

// List control that shows the active playlist.
// The playlist owns the items, the selection, and the focus. This view keeps no copy:
// it reads them from playlist_manager, writes user input back to playlist_manager,
// and repaints from the playlist callbacks. A change made in another panel and a change
// made here reach the screen through the same path.
class PlaylistView : public CListControlWithSelectionBase,
                     private playlist_callback_single_impl_base,
                     private play_callback_impl_base {
public:
	PlaylistView();
	~PlaylistView();

	// Call once, after the window exists.
	void AttachToPlaylist();

	const std::vector<GroupPreset>& Presets() const { return m_presets; }
	size_t ActivePreset() const { return m_activePreset; }
	void SelectPreset(size_t index);
	// What a panel shows a playlist with: a preset, or None.
	struct Grouping {
		size_t preset = 0;
		bool ungrouped = false;
	};
	// The panel's default, shown by every playlist that has no preset of its own (ApplyPlaylistPreset). The panel saves
	// it. Only the panel's saved settings and the Groups page's "Set as default" change it, or a pick in the Groups menu
	// while playlists keep no preset of their own.
	const Grouping& DefaultGrouping() const { return m_default; }
	// The default as the panel's saved settings give it. A name no preset has leaves the default.
	void SetDefaultPreset(const char* name);
	void SetDefaultUngrouped();
	// Shows a preset the user picked, and remembers it for the active playlist when that setting is on; without it the
	// preset is the panel's default. When the playlist is in the order of a column header click, it is sorted by the
	// preset again.
	void ChoosePreset(size_t index);
	// "Default (name)" in the Groups menu: the active playlist forgets what was picked for it and shows the default.
	void ChooseDefault();
	// Whether the active playlist shows the default: it has no preset of its own, or playlists keep none.
	bool FollowsDefault() const;
	// Whether the panel shows groups: a preset rather than "None".
	bool ShowsGroups() const;
	// Whether cover pictures show: there are groups, and the preset does not show the cover text alone. Without them
	// the cover column has no width, no cover is read, and a block is as tall as its text.
	bool ShowsCovers() const;
	// "None" in the Groups menu: a plain track list with no group headers, covers or labels.
	// The active preset is kept, so choosing it again brings the groups back as they were.
	void SetUngrouped();
	// SetUngrouped for a choice of the user, remembered for the active playlist like ChoosePreset.
	void ChooseUngrouped();
	// What lies under a point in client coordinates (panel_parts.h). Every handler that asks this goes through here.
	PanelPart PartAt(CPoint clientPoint) const;
	PartLayout LayoutAt(CPoint clientPoint) const;
	// The cover block of the part's row. SIZE_MAX for a header or nothing.
	size_t BlockOf(const PanelPart& part) const;
	void ReloadCover(size_t block);
	void ReloadAllCovers();
	void OpenCoverFolder(size_t block);
	void SortByActivePreset();
	// The playlist font of the host. The panel uses it unless the Preferences page sets another font.
	void SetHostFont(HFONT font);
	// The preset the panel shows, when it is saved. None for "None".
	std::optional<size_t> ShownPresetIndex() const;

	const std::vector<ColumnDef>& ColumnDefs() const { return m_columnDefs; }
	bool IsColumnShown(const std::string& name) const;
	void ToggleColumn(const std::string& name);
	// Reads the widths the user dragged, so call it when saving.
	ColumnLayout GetColumnLayout();
	void SetColumnLayout(const ColumnLayout& layout);
	ColumnLayout WithKnownColumns(ColumnLayout layout) const;
	// Columns per playlist (ViewSettings::columnsPerPlaylist). Whether the active playlist has columns of its own,
	// and whether it shows the panel's, which every playlist without columns of its own shows. While the setting is off
	// no playlist has its own, and the panel's are shown.
	bool HasOwnColumns();
	bool ShowsDefaultColumns();
	// "Use default columns": the active playlist forgets its own columns and shows the panel's.
	void UseDefaultColumns();
	// "Set current as default": the columns shown become the panel's, and the active playlist follows them.
	void SetColumnsAsDefault();
	// "Auto-size columns": the track columns fill the panel beside the cover and info columns,
	// in the proportions of their saved widths.
	bool IsAutoSizeColumns() const { return m_autoSizeColumns; }
	void SetAutoSizeColumns(bool on);
	// "Keep width" of the header menu, for the track column (a list column) whose title is at the point.
	std::optional<size_t> TrackColumnAt(CPoint screenPoint);
	bool IsWidthLocked(size_t column) const;
	bool IsAlwaysWidthLocked(size_t column) const { return IsRatingColumn(column) || IsLikeColumn(column); }
	void LockColumnWidth(size_t column, bool lock);

	// What panels.cpp tells each panel as something they share changes.
	void OnCustomColumnsChanged(const std::vector<std::pair<std::string, std::string>>& renames);
	static void RenamePlaylistColumns(const std::vector<std::pair<std::string, std::string>>& renames);
	void OnGroupPresetsChanged(const std::vector<std::pair<std::string, std::string>>& renames);
	// Takes the Groups page's choice for the active playlist, and shows it when the panel looks different with it.
	void ShowPageChoice();
	void TakeViewSettings(const ViewSettings& settings, PreviewChange change, bool columnsPerPlaylistSaved);
	// Builds the columns anew at the widths and places the user dragged them to.
	void RebuildShownColumns();
	// The fonts the panel draws tracks and group headers with. False when it has none yet.
	bool ReadFonts(LOGFONTW& track, LOGFONTW& header) const;

	BEGIN_MSG_MAP_EX(PlaylistView)
		MSG_WM_DESTROY(OnDestroy)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnPressStopsWheel)
		MESSAGE_HANDLER(WM_RBUTTONDOWN, OnPressStopsWheel)
		MESSAGE_HANDLER(WM_MBUTTONDOWN, OnPressStopsWheel)
		// Before the handlers that may take a message: this one sees every message and passes each on.
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnCoverLineMouse)
		MESSAGE_HANDLER(WM_MOUSEHOVER, OnCoverLineMouse)
		MESSAGE_HANDLER(WM_MOUSELEAVE, OnCoverLineMouse)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnCoverLineMouse)
		MESSAGE_HANDLER(WM_RBUTTONDOWN, OnCoverLineMouse)
		MESSAGE_HANDLER(WM_MBUTTONDOWN, OnCoverLineMouse)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnCoverLineMouse)
		MESSAGE_HANDLER(WM_MOUSEHWHEEL, OnCoverLineMouse)
		MESSAGE_HANDLER(WM_CONTEXTMENU, OnCoverLineMouse)
		MESSAGE_HANDLER(WM_TIMER, OnCoverLineFlowTimer)
		MESSAGE_HANDLER(WM_SETFOCUS, OnFocusChange)
		MESSAGE_HANDLER(WM_KILLFOCUS, OnFocusChange)
		MESSAGE_HANDLER(WM_KEYDOWN, OnShortcutKey)
		MESSAGE_HANDLER(WM_SYSKEYDOWN, OnShortcutKey)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnPinnedHeaderButton)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnStarButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnHeaderButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnCoverButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnDurationButtonDown)
		MESSAGE_HANDLER(WM_RBUTTONDOWN, OnPinnedHeaderButton)
		MESSAGE_HANDLER(WM_RBUTTONDOWN, OnPartRightButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONUP, OnCoverButtonUp)
		MESSAGE_HANDLER(WM_LBUTTONUP, OnLabelButtonUp)
		MESSAGE_HANDLER(kSelectSectionMessage, OnSelectPressedSection)
		MESSAGE_HANDLER(kCoverLoadsMessage, OnCoverLoadsFinished)
		MESSAGE_HANDLER(kTagsChangedMessage, OnTagsChanged)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseOnlyInPaint)
		MESSAGE_HANDLER(WM_PAINT, OnPaintShowTags)
		MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnPinnedHeaderButton)
		MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnStarButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnCoverDoubleClick)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnCoverWheel)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnCoverMouseMove)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnStarMouseMove)
		MESSAGE_HANDLER(WM_MOUSELEAVE, OnStarMouseMove)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnStarMouseMove)
		MESSAGE_HANDLER(WM_MOUSEWHEEL, OnSmoothWheel)
		MESSAGE_HANDLER(kSmoothScrollMessage, OnSmoothScrollFrame)
		NOTIFY_CODE_HANDLER(HDN_BEGINDRAG, OnHeaderBeginDrag)
		NOTIFY_CODE_HANDLER(HDN_ITEMCHANGING, OnHeaderItemChanging)
		NOTIFY_CODE_HANDLER(HDN_BEGINTRACK, OnHeaderBeginTrack)
		NOTIFY_CODE_HANDLER(HDN_ENDTRACK, OnHeaderEndTrack)
		NOTIFY_CODE_HANDLER(HDN_DIVIDERDBLCLICK, OnHeaderDividerDoubleClick)
		NOTIFY_CODE_HANDLER(NM_CUSTOMDRAW, OnChildCustomDraw)
		MESSAGE_HANDLER(kColumnDragEndedMessage, OnColumnDragEnded)
		MESSAGE_HANDLER(kColumnSlideMessage, OnColumnSlideFrame)
		MESSAGE_HANDLER(kEffectFrameMessage, OnEffectFrame)
		MESSAGE_HANDLER(WM_TIMER, OnSortIndicatorTimer)
		MESSAGE_HANDLER(WM_TIMER, OnSmoothScrollTimer)
		MESSAGE_HANDLER(WM_TIMER, OnClockTimer)
		MESSAGE_HANDLER(WM_TIMER, OnDropScrollTimer)
		// Last, so they see only the messages that reach the list control.
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnBandPress)
		MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnBandPress)
		MESSAGE_HANDLER(WM_RBUTTONDOWN, OnBandPress)
		MESSAGE_HANDLER(WM_RBUTTONDBLCLK, OnBandPress)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnBandMove)
		MESSAGE_HANDLER(WM_TIMER, OnBandMove)
		CHAIN_MSG_MAP(CListControlWithSelectionBase)
	END_MSG_MAP()

protected:
	t_size GetItemCount() const override;
	bool GetSubItemText(t_size item, t_size subItem, pfc::string_base& out) const override;

	groupID_t GetItemGroup(t_size item) const override;
	bool GetGroupHeaderText2(size_t baseItem, pfc::string_base& out) const override;
	int GetGroupHeaderHeight() const override;
	int GetItemHeight() const override;
	// Never the list control's own 50 ms glide (SW_SMOOTHSCROLL), which blocks the UI thread while it runs: keys, scroll
	// bar arrows and thumb drags move the view at once. The wheel has its own animation (OnSmoothWheel).
	bool UserEnabledSmoothScroll() const override { return false; }
	void RenderGroupHeaderText2(size_t baseItem, const CRect& headerRect, const CRect& updateRect, CDCHandle dc) override;
	// The track counts at the right end of the headers and labels follow the window's width,
	// so a change of width repaints the whole list, not only the uncovered strip.
	void ListHandleResize() noexcept override;
	int GetItemHeight2(size_t item) const override;
	int GetItemHeight2Content(size_t item, int height) const override;
	void RenderItem(t_size item, const CRect& itemRect, const CRect& updateRect, CDCHandle dc) override;
	void RenderTrackRow(t_size item, const CRect& rowRect, const CRect& updateRect, CDCHandle dc);
	COLORREF SelectionFill(bool focused) const;
	// The colour set on the Preferences page, or without one foobar2000's highlight colour, so it follows the colour
	// scheme. Hearts without a colour of their own take the stars'.
	COLORREF HeaderTextColor() const;
	COLORREF LabelTextColor() const;
	COLORREF StarFillColor() const;
	COLORREF LikeFillColor() const;
	void RenderSubItemText(t_size item, t_size subItem, const CRect& subItemRect, const CRect& updateRect, CDCHandle dc, bool allowColors) override;
	void RenderGroupOverlayColumn(size_t baseItem, size_t subItem, const CRect& albumColumnRect, const CRect& updateRect, CDCHandle dc) override;
	void RenderOverlay2(const CRect& updateRect, CDCHandle dc) override;
	void RenderItemText(t_size item, const CRect& itemRect, const CRect& updateRect, CDCHandle dc, bool allowColors) override;
	void RenderGroupOverlay(size_t baseItem, const CRect& groupWhole, const CRect& updateRect, CDCHandle dc) override;
	void OnViewOriginChange(CPoint delta) override;
	// True with pinned headers, so the list control does not shift the window's pixels itself: it would shift the pinned
	// header and the cover below it too, which stay in place (pinned_scroll.h). It then asks for the whole view to be
	// drawn, and OnViewOriginChange, which it calls next, shifts the pixels around them instead (ShiftAroundStillParts).
	// The list control asks this only as it moves the view, after the move and before it touches the window.
	bool FixedOverlayPresent() override;
	void RefreshDarkMode() override;
	void EnsureVisibleRectAbs(const CRect& rect) override;
	bool GetTooltipData(CPoint pointAbs, pfc::string_base& text, CRect& rect, CFontHandle& font) const override;
	void OnColumnHeaderClick(t_size listColumn) override;
	bool OnColumnHeaderDrag(t_size listColumn, t_size newPosition) override;

	t_size GetFocusItem() const override;
	void SetFocusItem(t_size index) override;
	void SetGroupFocusByItem(t_size item) override;
	size_t GetGroupFocus2() const override;
	bool IsItemSelected(t_size index) const override;
	void SetSelection(pfc::bit_array const& affected, pfc::bit_array const& status) override;
	t_size GetSelectionStart() const override { return m_selectionStart; }
	void SetSelectionStart(t_size index) override { m_selectionStart = index; }

	void RequestReorder(size_t const* order, size_t count) override;
	void RunDragDrop(const CPoint& origin, bool isRightClick) override;
	t_size InsertIndexFromPointEx(const CPoint& point, bool& inside) const override;
	void RequestRemoveSelection() override;
	void ExecuteDefaultAction(t_size index) override;
	void ExecuteDefaultActionGroup(t_size base, t_size count) override;
	uint32_t QueryDragDropTypes() const override { return dragDrop_reorder | dragDrop_external; }
	dragDropAccept_t DragDropAccept2(IDataObject* data) override;
	void OnDrop(IDataObject* data, CPoint screenPoint) override;
	pfc::com_ptr_t<IDataObject> MakeDataObject() override;
	// Ctrl+C / Ctrl+V and the Copy and Paste items of the track menu.
	void CopySelection();
	void PasteClipboard();

private:
	// What a list column shows. The cover and info columns have no script.
	struct ListColumn {
		titleformat_object::ptr script;
		ColumnKind kind = ColumnKind::Text;
		// Duration columns only. Used in place of script while the playing track counts down.
		titleformat_object::ptr countdownScript;
	};

	void OnDestroy();
	LRESULT OnFocusChange(UINT message, WPARAM, LPARAM, BOOL& handled);
	LRESULT OnShortcutKey(UINT, WPARAM key, LPARAM, BOOL& handled);
	LRESULT OnStarButtonDown(UINT message, WPARAM, LPARAM position, BOOL& handled);

	// A group header drawn at the top while its group's tracks scroll under it ("Pin group headers").
	struct PinnedHeader {
		size_t firstItem;
		// Client coordinates. Its top goes above the view when the next group's header pushes it out.
		CRect rect;
	};
	// rowsLower: as it was when the rows lay that many pixels lower on the window (before a move).
	std::optional<PinnedHeader> FindPinnedHeader(int rowsLower = 0) const;
	// The pinned header and the covers that did not move as the rows moved down by shift (pinned_scroll.h).
	std::vector<StillPart> StillPartsOfMove(int shift) const;
	void ShiftAroundStillParts(int shift);
	CRect CoverBlockContentRect(size_t block, const CRect& blockRect) const;
	CRect CoverPictureRect(const CRect& contentRect, int width, int height) const;
	std::optional<CRect> CoverPictureRectOf(size_t block) const;
	LRESULT OnPinnedHeaderButton(UINT message, WPARAM, LPARAM position, BOOL& handled);
	bool IsRatingColumn(size_t subItem) const;
	bool IsLikeColumn(size_t subItem) const;
	// The Duration cell of the playing track, whose time changes every second and switches on a click.
	bool IsPlayingDurationCell(size_t item, size_t subItem) const;
	// What a click on the column's header sorts by: the stars and the heart by where they are kept.
	static const char* SortPattern(const ColumnDef& def);
	void RenderLikeCell(size_t item, size_t subItem, const CRect& subItemRect, CDCHandle dc);
	void WriteLikeOf(size_t item, bool liked);
	int StarSlotWidth() const;
	void UpdateStarFont();
	// Text with its parts in their own shades: brackets dimmed when dimBrackets is set, and foobar2000's < > marks.
	void RenderTextParts(const char* text, const CRect& textRect, TextPainter::Align align, bool dimBrackets, CDCHandle dc);
	void RenderLeftText(const char* text, const CRect& textRect, CDCHandle dc);
	// A cell's text as its pattern gives it, with the colour marks that GetSubItemText leaves out.
	bool FormatCellText(t_size item, t_size subItem, pfc::string_base& out) const;
	void FormatShown(size_t item, const titleformat_object::ptr& script, pfc::string_base& out, titleformat_hook* hook = nullptr) const;
	void SortPlaylist(const char* pattern, bool descending);
	void SortByPreset(const GroupPreset& preset);
	GUID ActivePlaylistGuid() const;
	// ActivePlaylistGuid as text, empty when no playlist is active: how a drag (panel_drop.h) and the Groups page's
	// choices (PresetDraft) know a playlist.
	std::string ActivePlaylistKey() const;
	void ApplyPlaylistPreset();
	// True while ApplyPlaylistPreset shows a preset: its caller builds the groups next (ShowGrouping).
	bool m_groupsBuiltNext = false;
	void SaveScrollPosition();
	void RestoreScrollPosition();
	std::optional<StarPosition> StarAtPoint(CPoint clientPoint) const;
	LRESULT OnStarMouseMove(UINT message, WPARAM buttons, LPARAM position, BOOL& handled);
	void MoveStarHover(const std::optional<StarPosition>& at);
	void InvalidateStarCell(const std::optional<StarPosition>& at);
	int RatingOf(size_t item, size_t subItem) const;
	void WriteRatingOf(size_t item, int rating);
	void ClaimEditContext(bool claim);
	void ClaimSelection(bool claim);
	bool RunEditKey(WPARAM key);
	bool RunPageKey(WPARAM key);
	bool RunRefreshKey(WPARAM key);
	void MoveFocusWithModifiers(t_size index);
	void RebuildGroups();
	void OnPlaylistContentChanged();
	void OnRowsMoved();
	void ClearGroupFocus();
	int Scaled(int pixelsAt96Dpi) const;
	// Column widths between 96 DPI and the screen, rounded as the header rounds them.
	int ScreenWidth(WidthAt96Dpi width) const;
	int WidthAt96DpiOf(int screenWidth) const;
	WidthAt96Dpi ColumnWidthAt96Dpi(size_t column) const;
	int m_lastClientWidth = -1;
	void ApplyFonts();
	LRESULT OnCoverDoubleClick(UINT, WPARAM, LPARAM position, BOOL& handled);
	LRESULT OnCoverButtonDown(UINT, WPARAM keys, LPARAM position, BOOL& handled);
	size_t SelectCoverBlock(size_t block);
	void SelectForMenu(size_t first, size_t count);
	bool SelectPartWithModifiers(WPARAM keys, size_t first, size_t count);
	LRESULT OnCoverButtonUp(UINT, WPARAM, LPARAM, BOOL& handled);
	LRESULT OnCoverMouseMove(UINT, WPARAM buttons, LPARAM position, BOOL& handled);
	LRESULT OnPartRightButtonDown(UINT, WPARAM, LPARAM position, BOOL& handled);
	LRESULT OnHeaderButtonDown(UINT, WPARAM keys, LPARAM position, BOOL& handled);
	LRESULT OnLabelButtonUp(UINT, WPARAM, LPARAM, BOOL& handled);
	LRESULT OnSelectPressedSection(UINT, WPARAM, LPARAM, BOOL&);
	// The selection box the list control draws from a press it gets (BandRows). The panel keeps the press and the corner
	// the box last reached, to select as the list control does, but only the tracks the box touches.
	struct SelectionBand {
		CPoint originAbs;
		std::optional<CPoint> cornerAbs;
	};
	std::optional<SelectionBand> m_band;
	// While the list control takes a mouse move or a timer tick: the point it moves the box to, in client coordinates.
	std::optional<CPoint> m_bandPoint;
	LRESULT OnBandPress(UINT, WPARAM, LPARAM position, BOOL& handled);
	LRESULT OnBandMove(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
	bool SelectWithBand();
	RowRange BandRowsOf(const CRect& boxAbs) const;
	std::pair<size_t, size_t> SectionRangeOf(size_t item, size_t level) const;
	// What a drop at the point would do: DropAt (panel_drop.h) with the panel's facts there.
	DropResult DropHere(CPoint clientPoint) const;
	ShownPlaylist ShownForDrop() const;
	int DropLineAbs(const DropResult& drop) const;
	void DropPanelDrag(CPoint clientPoint);
	void PlaceDropMarkAgain();
	void EraseDropLine();
	LRESULT OnCoverWheel(UINT, WPARAM wheel, LPARAM, BOOL& handled);
	bool IsHiddenColumn(size_t column) const;
	bool InfoFollowsCover() const;
	bool IsCoverDrag(size_t column) const;
	int CoverSize() const;
	// The cover column's width: the album art and its margin on each side, whatever the panel saved.
	WidthAt96Dpi CoverColumnWidthAt96Dpi() const;
	void DragCoverColumn(int width);
	void PushTrackColumns(const std::vector<size_t>& onScreen, size_t divider, int requestedWidth);
	int CellContentWidth(size_t item, size_t column, CDCHandle dc);
	int ColumnContentWidth(size_t column);
	int FixedContentWidth(size_t column) const;
	int FixedContentWidth(ColumnKind kind) const;
	std::optional<int> LockedWidth(const ColumnLayout::Column& column) const;
	std::vector<int> FitTrackWidths(const std::vector<size_t>& columns, const std::vector<float>& weights, int available) const;
	void ShowTrackWidths(const std::vector<size_t>& onScreen, const std::vector<int>& widths);
	void FitColumnToContent(size_t column);
	LRESULT OnHeaderBeginDrag(int, LPNMHDR header, BOOL&);
	void WaitForColumnDrag(int x);
	void BeginColumnDrag(int column, int grabX);
	void MoveColumnDrag(int x);
	void EndColumnDrag(bool keep);
	void ShowColumnOrder(const std::vector<int>& order);
	bool RunColumnUndoKey(WPARAM key);
	// The columns as they are: the layout to rebuild them from, and, for the same columns, their list order, header order
	// and widths in pixels.
	struct ColumnState {
		ColumnLayout layout;
		std::vector<std::string> listNames;
		std::vector<int> order;
		std::vector<int> widths;
	};
	ColumnState CaptureColumnState();
	void RememberColumnState(ColumnState before);
	bool StepColumnState(std::vector<ColumnState>& from, std::vector<ColumnState>& to);
	void RestoreColumnState(const ColumnState& state);
	void SlideToColumnOrder(const std::vector<int>& order);
	LRESULT OnHeaderBeginTrack(int, LPNMHDR header, BOOL& handled);
	static double NowMs();
	bool AnimateColumnMoves() const;
	bool ColumnsMoving() const;
	std::optional<size_t> LiftedColumn() const;
	int ColumnOffset(size_t column) const;
	void DrawColumnFrame();
	void StartColumnClock();
	LRESULT OnColumnSlideFrame(UINT, WPARAM, LPARAM, BOOL&);
	void StartEffectClock();
	LRESULT OnDropScrollTimer(UINT, WPARAM timer, LPARAM, BOOL& handled);
	bool StepDropScroll(double nowMs);
	LRESULT OnEffectFrame(UINT, WPARAM, LPARAM, BOOL&);
	void SlideColumnWidths(const std::vector<size_t>& columns, const std::vector<int>& from, const std::vector<int>& to, std::function<void()> done);
	void FinishColumnWidthSlide();
	void ApplyColumnToggle(const std::string& name);
	double PopScaleOf(size_t item, size_t subItem, int star) const;
	void StartPop(size_t item, size_t subItem, int star);
	void DrawHeaderTitle(CDCHandle dc, size_t column, const CRect& itemRect);
	COLORREF HeaderTitleColor() const;
	void PaintMovingHeader(HWND window);
	void ShowCoverSize();
	// The row at the top of the view, and how far its top is from the view's top (zero or less).
	struct TopRow {
		size_t row;
		int offset;
	};
	TopRow CurrentTopRow() const;
	int ViewTopFor(const TopRow& top) const;
	void ResizeBlocks(TopRow top);
	LRESULT OnHeaderItemChanging(int, LPNMHDR header, BOOL& handled);
	LRESULT OnHeaderEndTrack(int, LPNMHDR header, BOOL& handled);
	LRESULT OnHeaderDividerDoubleClick(int, LPNMHDR header, BOOL& handled);
	LRESULT OnChildCustomDraw(int, LPNMHDR header, BOOL& handled);
	LRESULT DrawHeaderItem(NMCUSTOMDRAW& draw);
	LRESULT DrawTooltip(NMTTCUSTOMDRAW& draw);
	void ClearHeaderTitles();
	LRESULT OnColumnDragEnded(UINT, WPARAM column, LPARAM, BOOL&);
	void ApplyCoverColumnWidth();
	std::vector<size_t> TrackColumnsOnScreen() const;
	void SaveTrackColumnWeights();
	void KeepScreenWidths();
	void KeepScreenWidthsOfPlaylists() const;
	ColumnLayout WithScreenWidths(const ColumnLayout& layout) const;
	int TrackColumnRoom() const;
	bool CanReadTrackWidths() const;
	bool FitTrackColumns(bool updateView = true);
	void ApplyHeaderDragging();
	static LRESULT CALLBACK HeaderProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR view);
	CRect GetClientRectHook() const override;
	HFONT HeaderFont() const;
	// The lines of a group header: one per header line of the shown preset, or one plain line without groups. Their
	// places are made again only when the header font, the DPI or the preset's lines change, as the list control asks
	// for the header height all the time.
	struct HeaderLayout {
		struct Line {
			HeaderLineStyle style;
			bool holdsEnd = false;
		};
		std::vector<Line> lines;
		std::vector<int> heights;
		int height = 0;
	};
	const HeaderLayout& CurrentHeaderLayout() const;
	HFONT HeaderLineFont(size_t line) const;
	void RenderHeaderLine(const std::string& label, const std::string& summary, bool ruleWhenEmpty, CRect textRect, CDCHandle dc);
	HeaderLineSpans SplitLine(CDCHandle dc, const std::string& summary, int textWidth, CRect& textRect) const;
	bool GetHeaderLineTooltip(size_t baseItem, CPoint pointAbs, pfc::string_base& text, CRect& rect, CFontHandle& font) const;
	bool GetLabelLineTooltip(size_t item, CPoint pointAbs, pfc::string_base& text, CRect& rect, CFontHandle& font) const;
	bool IsPlayingItem(size_t item) const;
	void RefreshPlayingRow();
	void RefreshPlayingState();
	// The row last drawn as the playing track (RenderTrackRow), which may show it until drawn again.
	std::optional<size_t> m_playingRowDrawn;
	void InvalidateTrackRows(const bit_array& items);
	LRESULT OnDurationButtonDown(UINT, WPARAM, LPARAM position, BOOL& handled);
	int LabelLinesAbove(size_t item) const;
	int BlockRowsHeight(size_t block) const;
	int BlockHeight(size_t block) const;
	int BlockMinimumHeight(size_t block) const;
	bool UpdateBlocksWithoutArt();
	LRESULT OnCoverLoadsFinished(UINT, WPARAM, LPARAM, BOOL&);
	void ShowInfoColumn(bool show);
	void ShowGroupingColumns();
	// The preset the panel draws: the Groups page's choice for the active playlist, or else its own.
	const GroupPreset& ShownPreset() const;
	// Compiles the shown preset's patterns and lays the panel out for it. Capture the column widths before the shown
	// preset changes.
	void ShowGrouping();
	// Shows the grouping, keeping the shown preset when it is that one already.
	void UseGrouping(const Grouping& grouping);
	// A pick of the Groups menu: remembered for the active playlist, or without that the panel's default.
	void Choose(const Grouping& grouping);
	// What the playlist shows of its own: none when it shows the default.
	std::optional<Grouping> PlaylistOwnGrouping(t_size playlist) const;
	// What the active playlist shows, its own or the default, and with it whether it follows the default.
	Grouping ReadActiveGrouping();
	// Every panel shows the active playlist: each takes what is stored with it now.
	static void ShowStoredGrouping();
	// False when the active playlist cannot keep a preset of its own.
	bool RememberPlaylistGrouping(const std::string& name);
	const ColumnDef* FindColumnDef(const std::string& name) const;
	void CaptureColumnWidths();
	ColumnLayout CapturedLayout();
	void RebuildColumns();
	void ReloadPresets(const std::vector<std::pair<std::string, std::string>>& renames);
	void RenderSubgroupLabels(size_t item, const CRect& labelRect, CDCHandle dc);
	void RenderCover(size_t block, const CRect& blockRect, CDCHandle dc);
	void RenderInfoLines(size_t block, const CRect& blockRect, CDCHandle dc);
	// Where a line beside a cover is drawn.
	struct CoverLineRow {
		size_t line;
		CRect rect;
		// Right of the line's name, when it has one.
		CRect value;
		bool dimmed;
	};
	// The lines that take a row, top down from contentRect's top. The panel's font must be selected into dc.
	std::vector<CoverLineRow> CoverLineRows(size_t block, const CRect& contentRect, CDCHandle dc) const;
	// Where the cover's lines go, in client coordinates (CoverBlockContentRect). None without an info column.
	std::optional<CRect> CoverTextRect(size_t block) const;
	std::optional<CoverLineRow> CoverLineRowOf(size_t block, size_t line) const;
	// The cover and line drawn at the point, where nothing else lies over it (PartAt).
	struct CoverLineSpot {
		size_t block;
		size_t line;
		bool operator==(const CoverLineSpot&) const = default;
	};
	std::optional<CoverLineSpot> CoverLineAt(CPoint clientPoint) const;
	// The value of a cover line with every value it lists ("A, B, C, D" for "A, B, C +1").
	std::string WholeCoverLineValue(size_t block, size_t line) const;
	// The whole value when the line shows less than it: cut at its end, or listed with "+N". Nothing otherwise.
	struct WholeCoverLine {
		std::string text;
		int width;
		CRect value;
	};
	std::optional<WholeCoverLine> CutCoverLine(size_t block, size_t line) const;
	// The cover line under a resting pointer shows its whole value, moving to the left when it is too long for its place
	// (text_flow.h). It ends when the pointer leaves the line, at a scroll, press or menu, with another playlist or
	// preset, and when the window loses the foreground.
	struct CoverLineFlow {
		CoverLineSpot spot;
		// The cover's tracks and the line's value as drawn when it began, to find it again after the groups are built anew.
		std::pair<size_t, size_t> items;
		std::string shown;
		// Without a whole value the line shows all of itself already, and the pointer resting there changes nothing.
		std::optional<WholeCoverLine> whole;
		int distance = 0;
		double startMs = 0;
		int drawnOffset = 0;
		// Ends the flow when the window in front changes and the panel's is no longer it.
		std::unique_ptr<ForegroundWatch> foregroundWatch;
	};
	std::optional<CoverLineFlow> m_coverLineFlow;
	static constexpr UINT_PTR kCoverLineFlowTimer = 0x4750464c;
	bool PanelInForeground() const;
	LRESULT OnCoverLineMouse(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled);
	LRESULT OnCoverLineFlowTimer(UINT, WPARAM timer, LPARAM, BOOL& handled);
	void StartCoverLineFlow(const CoverLineSpot& spot);
	void EndCoverLineFlow();
	// After the groups were built again: the flow goes on when its cover and line show the same as before.
	void KeepCoverLineFlow();
	// Repaints the line as the time has it; true while it moves, so the effect clock draws the next frame. While it rests,
	// kCoverLineFlowTimer is set for when the rest ends.
	bool StepCoverLineFlow();
	void InvalidateCoverLine(const CoverLineSpot& spot);
	void RenderFlowingCoverLine(const CoverLineRow& row, CDCHandle dc);
	void UpdateCoverLineValues();
	// What the header lines, label rows and right ends show (ShowGroupTexts).
	void UpdateGroupTexts();
	// Reads the tracks for the fields of the whole group shown but not read yet (m_groupFieldsRead).
	void ReadMissingGroupValues();
	// The value of the cover line for the items from first up to end, with values for the group fields (LineValueOf).
	// coverText caches the cover text formatted last: its item, and the text cut into its lines, as several cover lines
	// can be pieces of one text. everyText: list every value, without "+N".
	std::string CoverLineValue(const CoverLine& line, const LineValuePlan& plan, const std::vector<titleformat_object::ptr>& pieceScripts,
	                           const titleformat_object::ptr& lineScript, size_t first, size_t end, const GroupValues& values,
	                           std::pair<size_t, std::vector<std::string>>& coverText, bool everyText = false) const;
	void LoadInfoLines();
	// Tag changes not shown yet, per item; empty when there are none. They are shown once for a run of changes
	// (kTagsChangedMessage), and before anything is painted or scrolled to.
	std::vector<bool> m_tagsChanged;
	static constexpr UINT kTagsChangedMessage = WM_APP + 47;
	void ShowChangedTags();
	void InvalidateBlockCell(size_t block, size_t column);
	void InvalidateCoversOf(const std::string& path);
	LRESULT OnTagsChanged(UINT, WPARAM, LPARAM, BOOL&);
	LRESULT OnPaintShowTags(UINT, WPARAM, LPARAM, BOOL& handled);
	LRESULT OnEraseOnlyInPaint(UINT, WPARAM dc, LPARAM, BOOL& handled);

	void on_items_added(t_size base, metadb_handle_list_cref items, const bit_array& selection) override;
	void on_items_reordered(const t_size* order, t_size count) override;
	void on_items_removing(const bit_array& mask, t_size oldCount, t_size newCount) override;
	void on_items_removed(const bit_array& mask, t_size oldCount, t_size newCount) override;
	void on_items_selection_change(const bit_array& affected, const bit_array& state) override;
	void on_item_focus_change(t_size from, t_size to) override;
	void on_items_modified(const bit_array& mask) override;
	void on_items_modified_fromplayback(const bit_array& mask, play_control::t_display_level level) override;
	void on_items_replaced(const bit_array& mask, const pfc::list_base_const_t<playlist_callback::t_on_items_replaced_entry>& entries) override;
	void on_item_ensure_visible(t_size index) override;
	void on_playlist_switch() override;

	void on_playback_new_track(metadb_handle_ptr) override { RefreshPlayingState(); }
	void on_playback_stop(play_control::t_stop_reason) override { RefreshPlayingState(); }
	void on_playback_pause(bool) override { RefreshPlayingState(); }
	void on_playback_time(double) override { RefreshPlayingRow(); }
	void on_playback_seek(double) override { RefreshPlayingRow(); }

	const playlist_manager::ptr m_playlists = playlist_manager::get();
	// Built-in columns first, then the shared custom columns.
	std::vector<ColumnDef> m_columnDefs;
	ColumnLayout m_layout = DefaultColumnLayout();
	// One entry per list column, in list column order.
	std::vector<ListColumn> m_listColumns;
	StarHover m_starHover;
	// The shared presets. Never empty.
	std::vector<GroupPreset> m_presets;
	// What the panel shows, but for the Groups page's choice (m_pageChoice).
	size_t m_activePreset = 0;
	bool m_ungrouped = false;
	Grouping m_default;
	// The active playlist has no preset of its own, so it shows m_default (ApplyPlaylistPreset).
	bool m_followsDefault = true;
	// The Groups page's choice for the active playlist, shown over m_activePreset and m_ungrouped (ShowPageChoice).
	std::optional<PresetPreview> m_pageChoice;
	// m_pageChoice is a choice for the active playlist itself, not the default chosen.
	bool m_pageChoiceIsOwn = false;
	bool m_autoSizeColumns = true;
	// True while this view sets column widths itself, so the header's notices of them are not taken for a drag.
	bool m_fittingColumns = false;
	// While the user drags the cover column's divider, the cover follows the width at the size held here (96 DPI).
	// The setting is saved, and every panel follows, when the drag ends.
	std::optional<int> m_dragCoverSize;
	// A track column's edge dragged while the columns fill the panel (PushTrackColumns): the track columns on screen,
	// the edge (right of columns[divider]), the pointer and the widths when the drag started, and the widths their
	// content needs.
	struct DividerDrag {
		std::vector<size_t> columns;
		size_t divider = 0;
		int startX = 0;
		std::vector<int> widths;
		std::vector<int> fits;
		std::vector<bool> fixedContent;
		std::vector<bool> locked;
	};
	std::optional<DividerDrag> m_dividerDrag;
	// A column title dragged to move its column (OnHeaderBeginDrag). Waiting: the title was pressed and moved a little,
	// but not yet held long or moved far enough to move its column (ColumnDragStarts), so letting go is still a click.
	// Ended lasts until the mouse button comes up, so the header's click and its further drag notices are ignored.
	enum class HeaderDrag { None, Waiting, Dragging, Ended };
	HeaderDrag m_headerDrag = HeaderDrag::None;
	// When and where the header was last pressed (header client x), and the column whose title waits to move.
	DWORD m_headerPressTime = 0;
	int m_headerPressX = 0;
	int m_waitingColumn = -1;
	// Off while several widths are set and the header is to be drawn once after them (HeaderProc).
	bool m_headerRedraws = true;
	std::optional<ColumnDrag> m_columnDrag;
	// The columns before each change of their order, widths or set, the latest last, and the changes undone, for Ctrl+Z
	// and Ctrl+Y. They last while those changes are the latest in the panel: a change of the playlist drops them, and
	// Ctrl+Z undoes the playlist again.
	std::vector<ColumnState> m_columnUndo;
	std::vector<ColumnState> m_columnRedo;
	// The columns when a column drag or an edge drag started, kept until it ends.
	std::optional<ColumnState> m_columnsBeforeDrag;
	// Columns sliding to new places during and after a column drag; none without animation. m_columnFrameMs is the
	// time of the frame being drawn, so every part of one frame puts a column at the same place.
	std::optional<ColumnSlides> m_columnSlides;
	SmoothScrollTimingThread m_columnClock;
	double m_columnFrameMs = 0;
	static constexpr UINT kColumnSlideMessage = WM_APP + 44;
	// The panel's other animations (effects.h), drawn once per display refresh while any runs: covers fading in, track
	// column widths sliding (then done runs), and a clicked heart or star popping (star 0 is the heart).
	SmoothScrollTimingThread m_effectClock;
	static constexpr UINT kEffectFrameMessage = WM_APP + 45;
	// Stop the paused clocks (PauseClock).
	static constexpr UINT_PTR kColumnClockTimer = 0x47504343;
	static constexpr UINT_PTR kEffectClockTimer = 0x47504345;
	void PauseClock(SmoothScrollTimingThread& clock, UINT_PTR timer);
	LRESULT OnClockTimer(UINT, WPARAM timer, LPARAM, BOOL& handled);
	struct ColumnWidthSlide {
		std::vector<size_t> columns;
		WidthSlide slide;
		std::function<void()> done;
	};
	std::optional<ColumnWidthSlide> m_columnWidthSlide;
	FadingPlaces m_fadingCovers;
	struct Pop {
		size_t item;
		size_t subItem;
		int star;
		double startMs;
	};
	std::optional<Pop> m_pop;
	// One per header line of the active preset.
	std::vector<titleformat_object::ptr> m_headerScripts;
	// The cover text (CoverLines::text), for the lines beside a cover.
	titleformat_object::ptr m_blockScript;
	// What splits the covers, and a script for each of its patterns.
	BlockKeyPlan m_blockKeyPlan;
	std::vector<titleformat_object::ptr> m_blockKeyScripts;
	std::vector<titleformat_object::ptr> m_subgroupScripts;
	// Rows of text kept beside each cover, one per line of m_coverLines. Zero hides the info column.
	int m_blockLineCount = 0;
	// The lines beside the covers (ResolveCoverLines), with a script for each line's pattern and its name as shown
	// (CoverLineNameText).
	CoverLines m_coverLines;
	std::vector<titleformat_object::ptr> m_coverLineScripts;
	std::vector<std::wstring> m_coverLineLabels;
	// How each line's value is made for a cover, with a script for each of its pieces (PlanLineValue).
	std::vector<LineValuePlan> m_coverValuePlans;
	std::vector<std::vector<titleformat_object::ptr>> m_coverPieceScripts;
	// The header lines, label rows and right ends formatted once the tracks are grouped, a script for each pattern.
	GroupTextPlan m_groupTextPlan;
	std::vector<titleformat_object::ptr> m_groupTextScripts;
	// The group fields the shown preset uses, and whether its header or label patterns do: then their keys are made
	// with the placeholder.
	GroupFieldSet m_groupFieldsShown = 0;
	bool m_groupFieldsInKeys = false;
	// The values of every run of tracks (GroupValueSums), with the facts read for the fields m_groupFieldsRead.
	GroupValueSums m_groupSums;
	GroupFieldSet m_groupFieldsRead = 0;
	// Per cover block, the value of each line and how it is drawn (cover_line_looks.h), formatted when the groups are
	// built, not when they are drawn.
	std::vector<std::vector<std::string>> m_coverLineValues;
	std::vector<std::vector<CoverLineLook>> m_coverLineLooks;
	GroupModel m_groups;
	CoverCache m_covers;
	// Measuring keeps laid-out lines for reuse, so the tooltip, which the list control asks of a const panel, measures too.
	mutable TextPainter m_text;
	// The text of the tooltip on screen, which the tooltip is drawn with (see DrawTooltip).
	mutable std::wstring m_tooltipText;
	ViewSettings m_settings = LoadViewSettings();
	HFONT m_hostFont = NULL;
	CFont m_trackFont;
	CFont m_headerFont;
	mutable HeaderLineFonts m_headerLineFonts;
	mutable HeaderLayout m_headerLayout;
	CFont m_playingFont;
	// The rating stars, from a Windows icon font when one is installed (StarFont).
	CFont m_starFont;
	int m_starFontHeight = 0;
	bool m_starFontIsIcons = false;
	// The last drag that entered from elsewhere. A drag that started in a panel is RunningPanelDrag.
	Drag m_outsideDrag;
	// The answer behind the drop mark the list control shows (InsertIndexFromPointEx).
	mutable DropResult m_drop;
	// Where the panel last drew its own drop line, in list coordinates (RenderOverlay2).
	std::optional<int> m_dropLineDrawnAbs;
	HeaderSortMemory<GUID> m_headerSort;
	// True while this view sorts the playlist itself, so its own reorder does not count as someone else's.
	bool m_sorting = false;
	// The playlist this view shows, so its scroll position can be saved after the switch to another one.
	GUID m_shownPlaylist = pfc::guid_null;
	// The section under the label row the left button went down on, until the button comes up or a drag starts.
	std::optional<std::pair<size_t, size_t>> m_pressedSection;
	// A left press on a cover that has not yet become a click or a drag: where it was, and the cover's tracks.
	struct CoverPress { CPoint point; size_t first; size_t count; };
	std::optional<CoverPress> m_coverPress;
	static constexpr UINT kSelectSectionMessage = WM_APP + 41;
	// Posted once for a run of finished cover loads, which may have found blocks without album art.
	static constexpr UINT kCoverLoadsMessage = WM_APP + 46;
	bool m_coverLoadsPosted = false;
	// Per block: the cover was read, there is none, and no stub image takes its place (collapseMissingArt).
	std::vector<bool> m_blockWithoutArt;
	// By file path, what finished loads told: true for no art. It outlives the cover cache's entries.
	std::unordered_map<std::string, bool> m_withoutArtByPath;
	// Smooth wheel scrolling (smooth_scroll.h). The helper is made on the first animated wheel turn.
	static constexpr UINT kSmoothScrollMessage = WM_APP + 42;
	static constexpr UINT_PTR kSmoothScrollTimer = 0x47504c53;
	// Posted when the user lets go of a column divider, with the column in wParam,
	// so the columns are rebuilt or refitted after the header is done with the drag.
	static constexpr UINT kColumnDragEndedMessage = WM_APP + 43;
	std::optional<SmoothScrollHelper> m_smoothScroll;
	// True while the helper moves the view, so that move does not end the animation.
	bool m_animatingWheel = false;
	// Set by FixedOverlayPresent for the OnViewOriginChange that follows it: the window showed the view before the move
	// in full (nothing was left to draw), so its pixels can be shifted.
	bool m_shiftPixelsNext = false;
	// Drop scrolling with smooth scrolling on (OnDropScrollTimer).
	DropScroll m_dropScroll;
	LRESULT OnSmoothWheel(UINT, WPARAM wheel, LPARAM, BOOL& handled);
	LRESULT OnPressStopsWheel(UINT, WPARAM, LPARAM, BOOL& handled);
	LRESULT OnSmoothScrollFrame(UINT, WPARAM, LPARAM, BOOL&);
	LRESULT OnSmoothScrollTimer(UINT, WPARAM timer, LPARAM, BOOL& handled);
	void StopSmoothScroll();
	// The sort arrow a header click puts on its column stays this long, then fades out (OnColumnHeaderClick).
	static constexpr UINT_PTR kSortIndicatorTimer = 0x47505341;
	static constexpr UINT kSortArrowShownMs = 2500;
	static constexpr double kSortArrowFadeMs = 500;
	struct SortArrow { size_t column; bool up; };
	SortArrow m_sortArrow = { 0, true };
	// When the arrow began to fade. Windows' own arrow has no opacity, so the panel draws the fading one (DrawFadingSortArrow).
	std::optional<double> m_sortArrowFadeStart;
	LRESULT OnSortIndicatorTimer(UINT, WPARAM timer, LPARAM, BOOL& handled);
	void HideSortIndicator();
	void InvalidateSortArrow();
	void DrawFadingSortArrow(CDCHandle dc, size_t column, const CRect& itemRect);
	void ForgetHeaderSort();
	// Item whose group header has keyboard focus, or SIZE_MAX. While set, no track row has focus in this view.
	size_t m_groupFocus = SIZE_MAX;
	t_size m_selectionStart = SIZE_MAX;
	std::optional<t_uint32> m_editContext;
	// Held while the panel has the focus, so panels that show the selected tracks (Selection Properties,
	// Album Art set to the selection) follow this playlist's selection.
	ui_selection_holder::ptr m_selectionHolder;
	// The row at the top of the view before rows are removed (on_items_removing, KeepTopRow).
	std::optional<TopRow> m_topBeforeRemoval;
	// Columns per playlist (EnterPlaylistColumns). The layout on entering is set while a playlist is shown with the
	// setting on, and tells a change apart.
	DefaultColumns m_defaultColumns{ m_settings.columnsPerPlaylist };
	std::optional<ColumnLayout> m_layoutOnEnter;
	GUID m_columnsPlaylist = pfc::guid_null;
	static std::optional<ColumnLayout> PlaylistColumns(t_size playlist);
	static void SetPlaylistColumns(t_size playlist, const ColumnLayout& layout);
	void EnterPlaylistColumns();
	void LeavePlaylistColumns();
	void SyncColumnsPerPlaylist(bool savedOn);
	void ForgetPlaylistColumns();
	void ShowDefaultColumns();
	void KeepTopRow(const TopRow& before, const bit_array& removed, size_t oldCount);
};
