#include "stdafx.h"

#include "view/playlist_view_internal.h"
#include "common/text_flow.h"

// The window under the pointer gets mouse moves when it is not active too; the text moves only in the active window.
bool PlaylistView::PanelInForeground() const {
	const HWND foreground = ::GetForegroundWindow();
	return IsWindowVisible() && foreground && ::GetAncestor(foreground, GA_ROOTOWNER) == ::GetAncestor(m_hWnd, GA_ROOTOWNER);
}

std::optional<CRect> PlaylistView::CoverTextRect(size_t block) const {
	if (!ShowsGroups() || block >= m_groups.BlockCount() || m_groups.ItemCount() != GetItemCount()) return std::nullopt;
	const size_t first = m_groups.BlockAt(block).firstItem;
	const CRect cell = GetSubItemRect(first, kInfoColumn);
	if (cell.Width() <= 0) return std::nullopt;
	const int top = GetItemRect(first).top;
	return CoverBlockContentRect(block, CRect(cell.left, top, cell.right, top + BlockHeight(block)));
}

std::optional<PlaylistView::CoverLineRow> PlaylistView::CoverLineRowOf(size_t block, size_t line) const {
	const std::optional<CRect> content = CoverTextRect(block);
	if (!content) return std::nullopt;
	CWindowDC dc(m_hWnd);
	SelectObjectScope fontScope(dc, static_cast<HGDIOBJ>(GetFont()));
	for (const CoverLineRow& row : CoverLineRows(block, *content, dc.m_hDC)) {
		if (row.line == line) return row;
	}
	return std::nullopt;
}

std::optional<PlaylistView::CoverLineSpot> PlaylistView::CoverLineAt(CPoint clientPoint) const {
	const PanelPart part = PartAt(clientPoint);
	if (part.kind != PanelPartKind::InfoColumn) return std::nullopt;
	const size_t block = BlockOf(part);
	const std::optional<CRect> content = CoverTextRect(block);
	if (!content || !content->PtInRect(clientPoint)) return std::nullopt;
	CWindowDC dc(m_hWnd);
	SelectObjectScope fontScope(dc, static_cast<HGDIOBJ>(GetFont()));
	for (const CoverLineRow& row : CoverLineRows(block, *content, dc.m_hDC)) {
		if (clientPoint.y >= row.rect.top && clientPoint.y < row.rect.bottom) return CoverLineSpot{ block, row.line };
	}
	return std::nullopt;
}

std::string PlaylistView::WholeCoverLineValue(size_t block, size_t line) const {
	if (block >= m_groups.BlockCount() || line >= m_coverLines.lines.size()) return {};
	const auto [first, end] = m_groups.BlockItems(block);
	std::pair<size_t, std::vector<std::string>> coverText(SIZE_MAX, std::vector<std::string>());
	return CoverLineValue(m_coverLines.lines[line], m_coverValuePlans[line], m_coverPieceScripts[line], m_coverLineScripts[line], first, end,
		m_groupSums.Of(first, end), coverText, true);
}

std::optional<PlaylistView::WholeCoverLine> PlaylistView::CutCoverLine(size_t block, size_t line) const {
	const std::optional<CoverLineRow> row = CoverLineRowOf(block, line);
	if (!row) return std::nullopt;
	const std::string whole = WholeCoverLineValue(block, line);
	CWindowDC dc(m_hWnd);
	SelectObjectScope fontScope(dc, static_cast<HGDIOBJ>(GetFont()));
	const int width = m_text.Width(dc.m_hDC, View(pfc::stringcvt::string_os_from_utf8(WithoutColorMarks(whole).c_str())));
	if (width <= row->value.Width() && whole == m_coverLineValues[block][line]) return std::nullopt;
	return WholeCoverLine{ whole, width, row->value };
}

// Each move of the pointer may leave the line. A rest of the pointer (WM_MOUSEHOVER, which the list control asks for
// its tooltips, after Windows' hover time) starts the line it rests on. Every message goes on to the handlers after.
LRESULT PlaylistView::OnCoverLineMouse(UINT message, WPARAM wParam, LPARAM lParam, BOOL& handled) {
	handled = FALSE;
	const WPARAM anyButton = MK_LBUTTON | MK_RBUTTON | MK_MBUTTON | MK_XBUTTON1 | MK_XBUTTON2;
	const bool resting = message == WM_MOUSEMOVE || message == WM_MOUSEHOVER;
	if (!resting || (wParam & anyButton) != 0) {
		EndCoverLineFlow();
		return 0;
	}
	const std::optional<CoverLineSpot> spot = CoverLineAt(CPoint(lParam));
	if (m_coverLineFlow && (!spot || m_coverLineFlow->spot != *spot)) EndCoverLineFlow();
	if (message == WM_MOUSEHOVER && spot && !m_coverLineFlow) StartCoverLineFlow(*spot);
	return 0;
}

void PlaylistView::StartCoverLineFlow(const CoverLineSpot& spot) {
	if (!PanelInForeground() || spot.block >= m_coverLineValues.size()) return;
	CoverLineFlow flow;
	flow.spot = spot;
	flow.items = m_groups.BlockItems(spot.block);
	flow.shown = m_coverLineValues[spot.block][spot.line];
	flow.whole = CutCoverLine(spot.block, spot.line);
	if (!flow.whole) return;
	m_coverLineFlow = std::move(flow);
	m_coverLineFlow->distance = (std::max)(0, m_coverLineFlow->whole->width - m_coverLineFlow->whole->value.Width());
	m_coverLineFlow->startMs = NowMs();
	m_coverLineFlow->foregroundWatch = std::make_unique<ForegroundWatch>([this] {
		if (!PanelInForeground()) EndCoverLineFlow();
	});
	TRACKMOUSEEVENT leave = { sizeof(leave), TME_LEAVE, m_hWnd, 0 };
	TrackMouseEvent(&leave);
	InvalidateCoverLine(spot);
	if (StepCoverLineFlow()) StartEffectClock();
}

void PlaylistView::EndCoverLineFlow() {
	if (!m_coverLineFlow) return;
	const bool drawn = m_coverLineFlow->whole.has_value();
	const CoverLineSpot spot = m_coverLineFlow->spot;
	m_coverLineFlow.reset();
	if (!m_hWnd) return;
	KillTimer(kCoverLineFlowTimer);
	if (drawn) InvalidateCoverLine(spot);
}

// The cover is found again by its tracks. A line whose value or whole value changed starts again from the pointer's next
// rest; one that did not goes on where it is.
void PlaylistView::KeepCoverLineFlow() {
	if (!m_coverLineFlow) return;
	CoverLineFlow& flow = *m_coverLineFlow;
	const size_t first = flow.items.first;
	bool same = ShowsGroups() && first < m_groups.ItemCount() && flow.spot.line < m_coverLines.lines.size();
	const size_t block = same ? m_groups.BlockIndexOf(first) : 0;
	same = same && m_groups.BlockItems(block) == flow.items && m_coverLineValues[block][flow.spot.line] == flow.shown;
	if (same && flow.whole) same = WholeCoverLineValue(block, flow.spot.line) == flow.whole->text;
	if (!same) {
		m_coverLineFlow.reset();
		if (m_hWnd) KillTimer(kCoverLineFlowTimer);
		return;
	}
	flow.spot.block = block;
}

bool PlaylistView::StepCoverLineFlow() {
	if (!m_coverLineFlow || !m_coverLineFlow->whole) return false;
	if (!PanelInForeground()) {
		EndCoverLineFlow();
		return false;
	}
	const CoverLineFlow& flow = *m_coverLineFlow;
	const TextFlowFrame frame = TextFlowAt(NowMs() - flow.startMs, flow.distance, TextFlowTimingAt(m_dpi.cx));
	if (frame.offset != flow.drawnOffset) InvalidateCoverLine(flow.spot);
	if (!frame.moving && flow.distance > 0) SetTimer(kCoverLineFlowTimer, static_cast<UINT>(std::ceil(frame.restLeftMs)));
	return frame.moving;
}

// The end of a rest. While the text moves, the effect clock draws it once per display refresh.
LRESULT PlaylistView::OnCoverLineFlowTimer(UINT, WPARAM timer, LPARAM, BOOL& handled) {
	if (timer != kCoverLineFlowTimer) {
		handled = FALSE;
		return 0;
	}
	KillTimer(kCoverLineFlowTimer);
	if (StepCoverLineFlow()) StartEffectClock();
	return 0;
}

void PlaylistView::InvalidateCoverLine(const CoverLineSpot& spot) {
	if (const std::optional<CoverLineRow> row = CoverLineRowOf(spot.block, spot.line)) InvalidateRect(row->value, FALSE);
}

// The line's name stays where it is; the value moves within its own place, clipped there.
void PlaylistView::RenderFlowingCoverLine(const CoverLineRow& row, CDCHandle dc) {
	CoverLineFlow& flow = *m_coverLineFlow;
	const int offset = TextFlowAt(NowMs() - flow.startMs, flow.distance, TextFlowTimingAt(m_dpi.cx)).offset;
	flow.drawnOffset = offset;
	DCStateScope state(dc);
	dc.IntersectClipRect(row.value);
	// Wider than the text, so no part of it ends in "…" where its parts measure a little wider than the whole.
	const int left = row.value.left - offset;
	const CRect textRect(left, row.value.top, left + flow.whole->width + Scaled(16), row.value.bottom);
	RenderTextParts(flow.whole->text.c_str(), textRect, TextPainter::Align::Left, false, dc);
}
