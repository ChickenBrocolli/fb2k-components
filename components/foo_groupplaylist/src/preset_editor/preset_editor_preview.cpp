#include "stdafx.h"

#include "preset_editor/preset_editor_preview.h"
#include "preset_editor/chip_parts.h"
#include "preset_editor/preset_editor_edit_parts.h"
#include "preset_editor/pattern_tools.h"
#include "preset_editor/preview_picks.h"
#include "columns/column_fit.h"
#include "groups/cover_line_looks.h"
#include "groups/group_keys.h"
#include "text/pattern_chips.h"
#include "language/ui_language.h"
#include "controls/ui_spacing.h"
#include "settings/view_settings.h"
#include "view/header_line.h"

// The left side of the preset editor: the preview's tracks as a panel would group them with the preset being edited. What a
// click on it opens on the right is in preview_picks.h.

namespace {

enum Action {
	kHeaderLine = 1,
	kCover,
	kInfoLine,
	kLabelLine,
	kRightEnd,
	kNextSplit,
};

// A piece of a sentence in its own colour.
struct Run {
	std::wstring text;
	COLORREF color;
	bool bold = false;
};

// Lays the runs out word by word in width from top-left, wrapping, and gives back the height.
int FlowRuns(Scene& scene, CDCHandle dc, const UiFonts& fonts, const std::vector<Run>& runs, const CRect& area) {
	const int lineHeight = fonts.lineHeight * 3 / 2;
	int x = area.left;
	int y = area.top;
	for (const Run& run : runs) {
		const HFONT font = run.bold ? fonts.bold.m_hFont : fonts.normal.m_hFont;
		size_t at = 0;
		while (at < run.text.size()) {
			size_t end = run.text.find(L' ', at);
			end = end == std::wstring::npos ? run.text.size() : end + 1;
			const std::wstring word = run.text.substr(at, end - at);
			const int width = TextWidth(dc, font, word);
			if (x > area.left && x + width > area.right) {
				x = area.left;
				y += lineHeight;
			}
			const CRect place(x, y, x + width, y + lineHeight);
			const COLORREF color = run.color;
			scene.Draw([=](CDCHandle target) { DrawTextIn(target, font, color, word, place, DT_SINGLELINE | DT_VCENTER); });
			x += width;
			at = end;
		}
	}
	return y + lineHeight - area.top;
}

// The panel's text, through the painter the panel draws with, so it follows the "Text rendering" setting (DirectWrite or
// GDI). The editor's own words stay GDI text.
void DrawPanelText(TextPainter& painter, CDCHandle dc, HFONT font, COLORREF color, const std::wstring& text, const CRect& rect, TextPainter::Align align, bool ellipsis) {
	const HFONT old = dc.SelectFont(font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(color);
	painter.Draw(dc, text, rect, align, ellipsis);
	dc.SelectFont(old);
}

int PanelTextWidth(TextPainter& painter, CDCHandle dc, HFONT font, const std::wstring& text) {
	const HFONT old = dc.SelectFont(font);
	const int width = painter.Width(dc, text);
	dc.SelectFont(old);
	return width;
}

// The field names a line shows, by their menu names, in order and once each. leaveOutBitrate for cover keys, which
// the bitrate never splits. splitsOnly leaves out the info lines that list.
std::vector<std::string> FieldNamesOf(const std::vector<PresetLine>& lines, PresetLineKind kind, bool shownOnly, bool leaveOutBitrate, bool splitsOnly = false) {
	std::vector<std::string> names;
	for (const PresetLine& line : lines) {
		if (line.kind != kind || (shownOnly && !line.shown) || (splitsOnly && !LineSplits(line))) continue;
		for (const PatternChip& chip : ChipsOfPattern(line.pattern)) {
			if (chip.kind != PatternChip::Kind::Field || (leaveOutBitrate && IsLeftOutOfBlockKeys(chip.text))) continue;
			const std::string name = ShortFieldName(chip.text);
			if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(name);
		}
	}
	return names;
}

std::wstring JoinNames(const std::vector<std::string>& names) {
	std::string joined;
	for (const std::string& name : names) joined += (joined.empty() ? "" : ", ") + name;
	return Wide(joined);
}

// A frame of width inside place, so it changes no layout.
void DrawOutline(Scene& scene, const CRect& place, COLORREF color, int width) {
	scene.Draw([=](CDCHandle target) {
		target.FillSolidRect(CRect(place.left, place.top, place.right, place.top + width), color);
		target.FillSolidRect(CRect(place.left, place.bottom - width, place.right, place.bottom), color);
		target.FillSolidRect(CRect(place.left, place.top, place.left + width, place.bottom), color);
		target.FillSolidRect(CRect(place.right - width, place.top, place.right, place.bottom), color);
	});
}

// A cover as the panel draws it (RenderCover): fitted inside the square, in its middle, keeping its transparency.
void DrawCoverIn(CDCHandle dc, HBITMAP cover, int madeForPixels, const CRect& square) {
	BITMAP dimensions = {};
	if (!GetObject(cover, sizeof(dimensions), &dimensions) || madeForPixels <= 0) return;
	CDC memory;
	memory.CreateCompatibleDC(dc);
	const HBITMAP old = memory.SelectBitmap(cover);
	const int width = MulDiv(dimensions.bmWidth, square.Width(), madeForPixels);
	const int height = MulDiv(dimensions.bmHeight, square.Height(), madeForPixels);
	const int left = square.left + (square.Width() - width) / 2;
	const int top = square.top + (square.Height() - height) / 2;
	const BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
	dc.AlphaBlend(left, top, width, height, memory, 0, 0, dimensions.bmWidth, dimensions.bmHeight, blend);
	memory.SelectBitmap(old);
}

} // namespace

void PresetPreviewPane::Create(HWND parent, EditorHost* host) {
	m_host = host;
	m_collapseMissingArt = LoadViewSettings().collapseMissingArt;
	// A cover that arrives can change a block's height (m_collapseMissingArt), so the preview is laid out again.
	m_covers = std::make_unique<CoverCache>([this](const std::string&) {
		if (m_pane.m_hWnd) m_pane.Relayout();
	});
	m_pane.Create(parent, this);
}

COLORREF PresetPreviewPane::CanvasBackground(CanvasPane&) {
	return m_host->Palette().box;
}

COLORREF PresetPreviewPane::CanvasThumbColor(CanvasPane&) {
	return m_host->Palette().faint;
}

void PresetPreviewPane::CanvasOverlay(CanvasPane& pane, CDCHandle dc) {
	edit_parts::DrawFloatingShadows(*m_host, pane, dc);
}

// Once the Labels row part is picked, the first label row comes into view, unless one is in view already. With none in the
// whole playlist, the top, which says so; with some only outside the preview's tracks, the preview stays.
void PresetPreviewPane::CanvasPlaced(CanvasPane& pane) {
	if (!m_showLabels) return;
	m_showLabels = false;
	if (m_labelTops.empty()) {
		if (m_host->State().labelRowsInPlaylist == false) pane.ScrollTo(0);
		return;
	}
	const int top = pane.ScrollTop();
	const int bottom = top + pane.ClientHeight();
	for (const int label : m_labelTops) {
		if (label >= top && label + m_labelRowHeight <= bottom) return;
	}
	pane.ScrollTo(m_labelTops.front() - m_host->Fonts().Px(24));
}

int PresetPreviewPane::ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) {
	const EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	const PreviewData& preview = state.preview;
	const int margin = fonts.Px(spacing::kWindowMargin);
	const int line = fonts.lineHeight;
	const int row = line * 8 / 5;
	// The tracks, labels, info lines and headers in the box are in the panel's fonts.
	const int trackRow = fonts.trackLineHeight * 3 / 2;
	const int headerRow = fonts.headerLineHeight + fonts.Px(10);
	const int right = BoxRight(fonts, width);
	TextPainter* painter = &m_text;

	m_splits.clear();
	m_labelTops.clear();
	m_labelRowHeight = trackRow;
	if (state.part == EditorPart::Label && m_seenPart != EditorPart::Label) m_showLabels = true;
	m_seenPart = state.part;

	int y = 0;

	const int boxTop = y;
	const int inner = margin + fonts.Px(spacing::kPanelInset);
	const int innerRight = right - fonts.Px(spacing::kPanelInset);
	Scene inside;
	y += fonts.Px(spacing::kPanelTopInset);
	const bool labelLines = CountOfKind(state.lines, PresetLineKind::Label) > 0;
	if (!preview.empty.empty()) {
		const std::wstring empty = Wide(preview.empty);
		const CRect place(inner, y, innerRight, y + trackRow);
		inside.Draw([=, &fonts, &palette](CDCHandle target) { DrawTextIn(target, fonts.track, palette.muted, empty, place, DT_SINGLELINE | DT_VCENTER); });
		y += trackRow;
	} else if (state.part == EditorPart::Label && labelLines && !preview.labelRowShown && state.labelRowsInPlaylist == false) {
		// Only when label lines exist and none of them makes a row; with no lines the right side says what lines would do.
		const std::wstring none = TrW("No label rows in this playlist");
		const CRect place(inner, y, innerRight, y + trackRow);
		inside.Draw([=, &fonts, &palette](CDCHandle target) { DrawTextIn(target, fonts.normal, palette.label, none, place, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS); });
		y += trackRow + fonts.Px(6);
	}
	const GroupModel& model = preview.model;
	const bool covers = ShowsCoverImage(state.preset.coverDisplay);
	const bool infos = ShowsCoverText(state.preset.coverDisplay);
	const int coverSize = covers ? fonts.Px(104) : 0;
	const int infoLeft = inner + (covers ? coverSize + fonts.Px(14) : 0);
	const int infoWidth = infos ? (std::max)(0, (std::min)(fonts.Px(170), innerRight - infoLeft)) : 0;
	// As in the panel (FitTrackColumns): the cover and info columns keep their widths and the track columns share what is
	// left. The title gives first; then the number and the length, in proportion, cut with "…".
	const int trackLeft = (std::min)(infoLeft + (infos ? infoWidth + fonts.Px(12) : 0), innerRight);
	const int trackRoom = innerRight - trackLeft;
	std::vector<int> trackFixed = { fonts.Px(32), fonts.Px(52) };
	const bool trackCut = trackRoom < trackFixed[0] + trackFixed[1];
	if (trackCut) trackFixed = FitColumnWidths({ static_cast<float>(trackFixed[0]), static_cast<float>(trackFixed[1]) }, trackRoom);
	const int numberWidth = trackFixed[0];
	const int lengthWidth = trackFixed[1];
	const auto selected = [&](size_t lineIndex) { return state.line == lineIndex; };
	const auto band = [&](const CRect& place, COLORREF color) {
		inside.Draw([=, &fonts, &palette](CDCHandle target) {
			target.FillSolidRect(place, BlendColor(color, palette.box, 0.14));
			target.FillSolidRect(CRect(place.left, place.top, place.left + fonts.Px(spacing::kStripeWidth), place.bottom), color);
		});
	};
	// The header lines, each in its own font and as tall as the panel's rules make it (HeaderLineHeights). Which lines there
	// are goes by the preview's texts, which can be older than state.lines while something is typed.
	std::vector<HeaderLineCell> headerCells;
	m_headerFonts.Use(fonts.header, static_cast<int>(fonts.scale * 96 + 0.5));
	for (const PreviewData::HeaderRow& row : preview.headerLines) headerCells.push_back({ m_headerFonts.CellHeight(state.lines[row.line].style), row.endShown });
	const int plainCell = m_headerFonts.CellHeight({});
	const std::vector<int> headerHeights = HeaderLineHeights(headerCells, plainCell, headerRow - plainCell);
	for (size_t album = 0; album < model.AlbumCount(); ++album) {
		if (album > 0) y += fonts.Px(14);
		const PreviewData::Album& shown = preview.albums[album];
		for (size_t header = 0; header < shown.headers.size(); ++header) {
			const bool hasLine = header < preview.headerLines.size();
			const size_t lineIndex = hasLine ? preview.headerLines[header].line : 0;
			const size_t headerEnd = RightEndOf(state.lines, lineIndex);
			const HFONT font = m_headerFonts.Font(hasLine ? state.lines[lineIndex].style : HeaderLineStyle{});
			const CRect place(inner - fonts.Px(4), y, innerRight, y + (hasLine ? headerHeights[header] : headerRow));
			if (selected(lineIndex)) band(place, palette.header);
			const std::wstring text = Wide(shown.headers[header]);
			const std::wstring summary = Wide(shown.headerEnds[header]);
			const int textWidth = PanelTextWidth(m_text, dc, font, text);
			const int summaryWidth = summary.empty() ? 0 : PanelTextWidth(m_text, dc, fonts.track, summary);
			// The title and the count share the line as in the panel (SplitHeaderLine).
			const int lineRight = place.right - fonts.Px(4);
			const HeaderLineSpans spans = SplitHeaderLine({ place.left + fonts.Px(10), lineRight }, lineRight,
				{ textWidth, summaryWidth, PanelTextWidth(m_text, dc, fonts.track, kShortestRightEnd) }, 0, fonts.Px(14));
			const bool summaryShown = spans.summary.right > spans.summary.left;
			const CRect endPlace(spans.summary.left - fonts.Px(6), place.top, place.right, place.bottom);
			if (summaryShown && selected(headerEnd)) band(endPlace, palette.header);
			inside.Draw([=, &fonts, &palette](CDCHandle target) {
				// A long header stops with "…" before the count, as in the panel; without a count, where one would start.
				const int textEnd = summaryShown ? spans.text.right : lineRight - fonts.Px(14);
				const CRect textPlace(place.left + fonts.Px(10), place.top, (std::min)(static_cast<int>(place.left) + fonts.Px(10) + textWidth, textEnd), place.bottom);
				DrawPanelText(*painter, target, font, palette.header, text, textPlace, TextPainter::Align::Left, true);
				const int ruleLeft = textPlace.right + fonts.Px(10);
				const int ruleRight = (summaryShown ? spans.summary.left : lineRight) - fonts.Px(6);
				const int ruleY = textPlace.CenterPoint().y;
				if (ruleRight > ruleLeft) target.FillSolidRect(CRect(ruleLeft, ruleY, ruleRight, ruleY + 1), BlendColor(palette.header, palette.box, 0.45));
				if (summaryShown) {
					const CRect summaryPlace(spans.summary.left, place.top, spans.summaryCut ? spans.summary.right : place.right, place.bottom);
					DrawPanelText(*painter, target, fonts.track, palette.muted, summary, summaryPlace, TextPainter::Align::Left, spans.summaryCut);
				}
			});
			inside.Hit(place, kHeaderLine, lineIndex);
			if (summaryShown) inside.Hit(endPlace, kRightEnd, headerEnd);
			y = place.bottom;
		}
		y += fonts.Px(4);
		for (size_t block = model.AlbumAt(album).firstBlock; block < model.AlbumBlockEnd(album); ++block) {
			const PreviewData::Block& cover = preview.blocks[block];
			const int blockTop = y;
			// Lit by the flash of "3 splits ›" (ShowNextSplit).
			const bool lit = m_flashBlock == block && (m_flashSteps == 4 || m_flashSteps == 2);
			std::vector<bool> dimmed;
			if (infos) {
				for (const PreviewData::InfoRow& info : cover.rows) dimmed.push_back(info.dimmed);
			}
			const std::vector<size_t> flashRows = lit ? RowsThatFlash(dimmed) : std::vector<size_t>();
			const COLORREF flashColor = BlendColor(palette.bandBorder, palette.box, 0.35);
			const PreviewTrack& coverTrack = cover.track;
			const bool withoutArt = covers && !coverTrack.sample && m_collapseMissingArt && m_covers->KnowsPicture(coverTrack.handle, coverSize) && !m_covers->PictureSize(coverTrack.handle, coverSize);
			const int coverHeight = covers && !withoutArt ? coverSize : 0;
			if (coverHeight > 0) {
				const CRect place(inner, blockTop, inner + coverSize, blockTop + coverSize);
				// A ring a few pixels off the picture, for the cover key line open or the Image row picked on the right.
				const bool open = state.imageRowPicked || (state.line < state.lines.size() && state.lines[state.line].kind == PresetLineKind::CoverKey);
				CoverCache* coverCache = m_covers.get();
				const PreviewTrack track = coverTrack;
				inside.Draw([=, &fonts, &palette](CDCHandle target) {
					if (open) {
						CRect ring = place;
						ring.InflateRect(fonts.Px(4), fonts.Px(4));
						FillRoundRect(target, ring, fonts.Px(5), palette.box, palette.cover, false, fonts.Px(spacing::kFocusBorder));
					}
					if (track.sample) DrawSampleCover(target, track.sample->album, place);
					else coverCache->DrawCover(track.handle, place.Width(), [&](HBITMAP bitmap, int madeForPixels, double) { DrawCoverIn(target, bitmap, madeForPixels, place); });
				});
				if (lit && flashRows.empty()) DrawOutline(inside, place, palette.bandBorder, fonts.Px(spacing::kFocusBorder));
				size_t keyLine = SIZE_MAX;
				for (size_t index = 0; index < state.lines.size(); ++index) {
					if (state.lines[index].kind == PresetLineKind::CoverKey) keyLine = index;
				}
				inside.Hit(place, kCover, keyLine);
			}
			int infoBottom = blockTop;
			// As in the panel (RenderInfoLines): a line's name in a paler colour, the values lined up after the longest name.
			int labelWidth = 0;
			for (const PreviewData::InfoRow& info : cover.rows) {
				if (!info.label.empty()) labelWidth = (std::max)(labelWidth, PanelTextWidth(m_text, dc, fonts.track, Wide(info.label)));
			}
			const int valueOffset = labelWidth > 0 ? labelWidth + fonts.Px(12) : 0;
			for (size_t row = 0; row < cover.rows.size(); ++row) {
				const PreviewData::InfoRow& info = cover.rows[row];
				const CRect place(infoLeft, infoBottom, infoLeft + infoWidth, infoBottom + trackRow);
				if (selected(info.line)) band(place, palette.cover);
				if (std::find(flashRows.begin(), flashRows.end(), row) != flashRows.end()) inside.Draw([=](CDCHandle target) { target.FillSolidRect(place, flashColor); });
				const std::wstring shownLabel = Wide(info.label);
				const std::wstring shownText = Wide(info.text);
				const HFONT font = infoBottom == blockTop ? fonts.trackBold.m_hFont : fonts.track.m_hFont;
				// A line the same as on the cover above is paler, as in the panel.
				const double kept = info.dimmed ? 1 - kDimmedCoverLinePercent / 100.0 : 1;
				const COLORREF color = BlendColor(palette.text, palette.box, kept);
				const COLORREF labelColor = BlendColor(BlendColor(palette.text, palette.box, 0.55), palette.box, kept);
				inside.Draw([=, &fonts, &palette](CDCHandle target) {
					const CRect textPlace(place.left + fonts.Px(10), place.top, place.right, place.bottom);
					if (!shownLabel.empty()) DrawPanelText(*painter, target, fonts.track.m_hFont, labelColor, shownLabel, textPlace, TextPainter::Align::Left, true);
					DrawPanelText(*painter, target, font, color, shownText, CRect(textPlace.left + (shownLabel.empty() ? 0 : valueOffset), place.top, place.right, place.bottom), TextPainter::Align::Left, true);
				});
				if (info.line < state.lines.size()) inside.Hit(place, kInfoLine, info.line);
				infoBottom += place.Height();
			}
			// The rows the panel keeps for the info lines, also those an empty value leaves free.
			const int infoRowsBottom = blockTop + (infos ? static_cast<int>(preview.infoRows) * trackRow : 0);
			int trackY = blockTop;
			const size_t first = model.BlockAt(block).firstItem;
			for (size_t item = first; item < first + model.BlockSize(block); ++item) {
				for (const GroupModel::LabelLine& labelLine : model.LabelLinesOf(item)) {
					if (labelLine.level >= preview.labelLines.size()) continue;
					const size_t lineIndex = preview.labelLines[labelLine.level];
					const size_t labelEnd = RightEndOf(state.lines, lineIndex);
					const CRect place(trackRoom > 0 ? trackLeft - fonts.Px(4) : innerRight, trackY, innerRight, trackY + trackRow);
					m_labelTops.push_back(place.top);
					if (selected(lineIndex)) band(place, palette.label);
					const std::wstring shownText = Wide(labelLine.text);
					const int textWidth = PanelTextWidth(m_text, dc, fonts.track, shownText);
					const std::wstring end = Wide(labelLine.end);
					const int endWidth = end.empty() ? 0 : PanelTextWidth(m_text, dc, fonts.track, end);
					// The label and the right end share the row as in the panel (SplitHeaderLine).
					const int lineRight = place.right - fonts.Px(6);
					const HeaderLineSpans spans = SplitHeaderLine({ place.left + fonts.Px(10), lineRight }, lineRight,
						{ textWidth, endWidth, PanelTextWidth(m_text, dc, fonts.track, kShortestRightEnd) }, 0, fonts.Px(10));
					const bool endShown = spans.summary.right > spans.summary.left;
					const CRect endPlace(spans.summary.left - fonts.Px(10), place.top, place.right, place.bottom);
					if (endShown && selected(labelEnd)) band(endPlace, palette.label);
					inside.Draw([=, &fonts, &palette](CDCHandle target) {
						DrawPanelText(*painter, target, fonts.track, palette.label, shownText, CRect(place.left + fonts.Px(10), place.top, spans.text.right, place.bottom), TextPainter::Align::Left, true);
						const int ruleLeft = place.left + fonts.Px(20) + textWidth;
						const int ruleRight = endShown ? spans.text.right : place.right;
						if (ruleLeft < ruleRight) target.FillSolidRect(CRect(ruleLeft, place.CenterPoint().y, ruleRight, place.CenterPoint().y + 1), BlendColor(palette.label, palette.box, 0.4));
						if (endShown) DrawPanelText(*painter, target, fonts.track, palette.label, end, CRect(spans.summary.left, place.top, spans.summary.right, place.bottom), TextPainter::Align::Right, true);
					});
					inside.Hit(place, kLabelLine, lineIndex);
					if (endShown) inside.Hit(endPlace, kRightEnd, labelEnd);
					trackY += trackRow;
				}
				const PreviewData::Track& track = preview.tracks[item];
				const CRect place(trackLeft, trackY, innerRight, trackY + trackRow);
				const std::wstring number = Wide(track.number);
				const std::wstring title = Wide(track.title);
				const std::wstring length = Wide(track.length);
				inside.Draw([=, &fonts, &palette](CDCHandle target) {
					DrawPanelText(*painter, target, fonts.track, palette.muted, number, CRect(place.left, place.top, place.left + numberWidth, place.bottom), TextPainter::Align::Left, trackCut);
					DrawPanelText(*painter, target, fonts.track, palette.text, title, CRect(place.left + numberWidth, place.top, place.right - lengthWidth, place.bottom), TextPainter::Align::Left, true);
					DrawPanelText(*painter, target, fonts.track, palette.text, length, CRect(place.right - lengthWidth, place.top, place.right, place.bottom), TextPainter::Align::Right, trackCut);
				});
				trackY += trackRow;
			}
			if (cover.split) m_splits.push_back({ block, blockTop, (std::max)({ blockTop + coverHeight, infoBottom, infoRowsBottom }) });
			y = (std::max)({ blockTop + coverHeight, infoBottom, infoRowsBottom, trackY }) + fonts.Px(10);
		}
	}
	y += fonts.Px(6);
	// The summary is laid out once to measure it: the tracks take the height it leaves, and a thin line parts the two.
	Scene measured;
	const int summaryHeight = ComposeSummary(measured, dc, 0, margin, right);
	const int divider = (std::max)(y, pane.ClientHeight() - summaryHeight - 1);
	scene.Append(inside);
	scene.Draw([=, &palette](CDCHandle target) { target.FillSolidRect(CRect(margin + 1, divider, right - 1, divider + 1), palette.border); });
	return divider + 1 + ComposeSummary(scene, dc, divider + 1, margin, right);
}

int PresetPreviewPane::BoxRight(const UiFonts& fonts, int width) {
	return width - CanvasPane::BarSpace() - fonts.Px(spacing::kPaneGap);
}

CRect PresetPreviewPane::CardRect() const {
	if (!m_pane.m_hWnd) return CRect();
	CRect place;
	m_pane.GetWindowRect(place);
	::MapWindowPoints(nullptr, m_pane.GetParent(), reinterpret_cast<POINT*>(&place), 2);
	const UiFonts& fonts = m_host->Fonts();
	return CRect(place.left + fonts.Px(spacing::kWindowMargin), place.top - 1, place.left + BoxRight(fonts, place.Width()), place.bottom + 1);
}

// The card stays put and the tracks scroll on it, inside its edges.
bool PresetPreviewPane::CanvasShape(CanvasPane& pane, CRgn& inside) {
	CRect place;
	pane.GetWindowRect(place);
	::MapWindowPoints(nullptr, pane.GetParent(), reinterpret_cast<POINT*>(&place), 2);
	CRect card = CardRect();
	card.OffsetRect(-place.left, -place.top);
	CRgn shape;
	edit_parts::CardShape(m_host->Fonts(), card, shape, inside);
	return true;
}

size_t PresetPreviewPane::SplitCount() const {
	size_t splits = 0;
	for (const PreviewData::Block& block : m_host->State().preview.blocks) splits += block.split;
	return splits;
}

constexpr UINT_PTR kFlashTimer = 1;
constexpr UINT kFlashStepMs = 150;

// The cover goes to the middle of the preview, or as near as the scroll goes.
void PresetPreviewPane::ShowNextSplit() {
	if (m_splits.empty()) return;
	if (m_nextSplit >= m_splits.size()) m_nextSplit = 0;
	const SplitPlace& shown = m_splits[m_nextSplit++];
	m_pane.ScrollTo((shown.top + shown.bottom) / 2 - m_pane.ClientHeight() / 2);
	m_flashBlock = shown.block;
	m_flashSteps = 4;
	m_pane.SetTimer(kFlashTimer, kFlashStepMs);
	m_pane.Relayout();
}

void PresetPreviewPane::CanvasTimer(CanvasPane& pane, UINT_PTR timer) {
	if (timer != kFlashTimer) return;
	if (--m_flashSteps <= 0) {
		pane.KillTimer(kFlashTimer);
		m_flashBlock = SIZE_MAX;
	}
	pane.Relayout();
}

// The counts under the tracks and the rule in words, from top; gives back its height.
int PresetPreviewPane::ComposeSummary(Scene& scene, CDCHandle dc, int top, int margin, int right) {
	const EditorState& state = m_host->State();
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	const GroupModel& model = state.preview.model;
	const bool infos = ShowsCoverText(state.preset.coverDisplay);
	const int summaryTop = top;
	const CRect text(margin + fonts.Px(spacing::kPanelInset), top + fonts.Px(10), right - fonts.Px(spacing::kPanelInset), top + fonts.Px(10));
	const size_t labels = model.LabelLineCount();
	const bool korean = IsKoreanUi();
	std::vector<Run> runs;
	if (korean) {
		runs.push_back({ L"이 목록(곡 " + std::to_wstring(model.ItemCount()) + L"개): ", palette.text });
		runs.push_back({ L"머리글 " + std::to_wstring(model.AlbumCount()) + L"개", palette.header, true });
		runs.push_back({ L" · ", palette.text });
		runs.push_back({ L"표지 " + std::to_wstring(model.BlockCount()) + L"개", palette.cover, true });
		runs.push_back({ L" · ", palette.text });
		runs.push_back({ L"라벨 " + std::to_wstring(labels) + L"개", palette.label, true });
	} else {
		runs.push_back({ Wide("This list (" + TrackCount(model.ItemCount()) + "): "), palette.text });
		runs.push_back({ Wide(CountText(model.AlbumCount(), "header", "headers", "")), palette.header, true });
		runs.push_back({ L" · ", palette.text });
		runs.push_back({ Wide(CountText(model.BlockCount(), "cover", "covers", "")), palette.cover, true });
		runs.push_back({ L" · ", palette.text });
		runs.push_back({ Wide(CountText(labels, "label", "labels", "")), palette.label, true });
	}
	Scene sentences;
	int height = FlowRuns(sentences, dc, fonts, runs, text);
	runs.clear();
	const std::wstring headerFields = JoinNames(FieldNamesOf(state.lines, PresetLineKind::Header, false, false));
	const std::wstring keyFields = JoinNames(FieldNamesOf(state.lines, PresetLineKind::CoverKey, false, true));
	const std::wstring infoFields = infos ? JoinNames(FieldNamesOf(state.lines, PresetLineKind::CoverText, true, true, true)) : std::wstring();
	const std::wstring labelFields = JoinNames(FieldNamesOf(state.lines, PresetLineKind::Label, false, false));
	if (korean) {
		runs.push_back({ headerFields, palette.header });
		runs.push_back({ L"이(가) 같은 곡끼리 머리글 하나. 그 안에서 ", palette.text });
		runs.push_back({ keyFields, palette.cover });
		if (!infoFields.empty()) {
			runs.push_back({ L"이나 보이는 정보(", palette.text });
			runs.push_back({ infoFields, palette.cover });
			runs.push_back({ L")", palette.text });
		}
		runs.push_back({ L"이(가) 바뀌면 표지가 새로 나옵니다. ", palette.text });
		if (!labelFields.empty()) {
			runs.push_back({ labelFields, palette.label });
			runs.push_back({ L"이(가) 바뀌는 곳에 라벨 줄이 들어갑니다.", palette.text });
		}
	} else {
		runs.push_back({ L"Tracks with the same ", palette.text });
		runs.push_back({ headerFields, palette.header });
		runs.push_back({ L" share a header. Inside it, a new cover starts when ", palette.text });
		runs.push_back({ keyFields, palette.cover });
		if (!infoFields.empty()) {
			runs.push_back({ L" or a shown line (", palette.text });
			runs.push_back({ infoFields, palette.cover });
			runs.push_back({ L")", palette.text });
		}
		runs.push_back({ L" changes. ", palette.text });
		if (!labelFields.empty()) {
			runs.push_back({ L"A label row starts where ", palette.text });
			runs.push_back({ labelFields, palette.label });
			runs.push_back({ L" changes.", palette.text });
		}
	}
	height += FlowRuns(sentences, dc, fonts, runs, CRect(text.left, text.top + height, text.right, text.top + height));
	// Covers that split at every track are the trap of a cover key or info line with a value per track.
	if (model.ItemCount() > 1 && model.BlockCount() == model.ItemCount()) {
		runs = { { korean ? L"곡마다 표지가 나뉩니다. 표지 기준이나 보이는 정보 줄에 곡마다 다른 값(제목, 곡 번호, 길이)이 있는지 보세요."
		                  : L"Every track starts a new cover. Look for a value that differs per track (title, track number, length) in the cover key or a shown info line.",
		           palette.danger } };
		height += FlowRuns(sentences, dc, fonts, runs, CRect(text.left, text.top + height, text.right, text.top + height));
	}
	scene.Append(sentences);
	return text.top + height + fonts.Px(10) - summaryTop;
}

void PresetPreviewPane::CanvasMouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint point, const SceneHit* hit) {
	if (event != CanvasPane::Mouse::Up || !hit || !pane.IsClick()) return;
	const SceneHit* target = hit;
	EditorState& state = m_host->State();
	PreviewSpot spot;
	switch (target->action) {
	case kHeaderLine: spot = PreviewSpot::Header; break;
	case kCover: spot = PreviewSpot::Cover; break;
	case kInfoLine: spot = PreviewSpot::CoverText; break;
	case kLabelLine: spot = PreviewSpot::Label; break;
	case kRightEnd: spot = PreviewSpot::RightEnd; break;
	default: return;
	}
	// A cover's hit holds the cover's unit line; the others, their own line.
	const bool cover = spot == PreviewSpot::Cover;
	const PreviewPick pick = PickOfSpot(spot, cover ? SIZE_MAX : target->a, state.lines.size(), m_host->CodeView(), cover ? target->a : SIZE_MAX);
	if (pick.kind == PreviewPick::Kind::Line) OpenLine(state, pick.line);
	else if (pick.kind == PreviewPick::Kind::ImageRow) PickImageRow(state);
	else return;
	state.showSelection = true;
	m_host->SelectionChanged();
}

void SplitsButton::Create(HWND parent, EditorHost* host, PresetPreviewPane* preview) {
	m_host = host;
	m_preview = preview;
	m_pane.Create(parent, this, false);
	m_pane.SetTipLook(chip_parts::EditorTipLook(host->Fonts(), host->Palette()));
	// It only scrolls the preview: what is being typed keeps the keyboard.
	m_pane.SetTakesFocus(false);
}

void SplitsButton::PaletteChanged() {
	m_pane.SetTipLook(chip_parts::EditorTipLook(m_host->Fonts(), m_host->Palette()));
}

// "3 splits ›" or "나뉜 곳 3 ›".
std::wstring SplitsButton::Text() const {
	const size_t splits = m_preview->SplitCount();
	return (IsKoreanUi() ? L"나뉜 곳 " + std::to_wstring(splits) : Wide(CountText(splits, "split", "splits", ""))) + L" ›";
}

void SplitsButton::Place(int right, int top) {
	if (!m_pane.m_hWnd) return;
	const bool shown = m_preview->SplitCount() > 0;
	if (shown) {
		const UiFonts& fonts = m_host->Fonts();
		CClientDC dc(m_pane);
		const int width = TextWidth(dc.m_hDC, fonts.normal, Text()) + fonts.Px(16);
		m_pane.SetWindowPos(nullptr, right - width, top, width, fonts.Px(spacing::kEditBoxHeight), SWP_NOZORDER | SWP_NOACTIVATE);
	}
	m_pane.ShowWindow(shown ? SW_SHOWNA : SW_HIDE);
	m_pane.Relayout();
}

COLORREF SplitsButton::CanvasBackground(CanvasPane&) {
	return m_host->Palette().page;
}

int SplitsButton::ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle, int width) {
	const UiPalette& palette = m_host->Palette();
	const UiFonts& fonts = m_host->Fonts();
	const CRect place(0, 0, width, pane.ClientHeight());
	const std::wstring text = Text();
	const bool hot = pane.IsHot(kNextSplit);
	scene.Draw([=, &fonts, &palette](CDCHandle target) {
		FillRoundRect(target, place, fonts.Px(spacing::kRadius), hot ? palette.bandFill : palette.box, BlendColor(palette.bandBorder, palette.box, 0.5));
		DrawTextIn(target, fonts.normal, palette.bandBorder, text, place, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
	});
	scene.Hit(place, kNextSplit, 0, 0, true, TrW("Places where one group has more than one cover. Click to see the next one."));
	return place.Height();
}

void SplitsButton::CanvasOverlay(CanvasPane& pane, CDCHandle dc) {
	edit_parts::DrawFloatingShadows(*m_host, pane, dc);
}

void SplitsButton::CanvasMouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint, const SceneHit*) {
	if (event == CanvasPane::Mouse::Up && pane.IsClick()) m_preview->ShowNextSplit();
}
