#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "controls/canvas_pane.h"
#include "preset_editor/preset_editor_internal.h"
#include "text/text_painter.h"
#include "view/cover_cache.h"
#include "view/header_line_fonts.h"

// The left side of the preset editor: the preview. With the Labels row part picked, it brings a label row into view, or
// says at the top that the playlist has none.
class PresetPreviewPane : private CanvasPane::Owner {
public:
	void Create(HWND parent, EditorHost* host);
	void Relayout() { m_pane.Relayout(); }
	// The answer to whether the playlist has label rows came after the Labels row part was picked: with none, the top,
	// which says so, comes into view.
	void LabelAnswerArrived() {
		m_showLabels = true;
		m_pane.Relayout();
	}
	HWND Window() const { return m_pane.m_hWnd; }
	void ScrollToTop() { m_pane.ScrollTo(0); }
	// How many covers split from the one above in their group, for "3 splits ›" (SplitsButton).
	size_t SplitCount() const;
	// Scrolls to the next such cover (the first again after the last) and flashes twice its lines that differ from the cover
	// above, or its picture's outline when none does.
	void ShowNextSplit();
	// The right edge of the card with the tracks in a pane width wide: its scroll bar stands in the gap after the card.
	static int BoxRight(const UiFonts& fonts, int width);
	// The card the preview lies on, in the editor window's coordinates: from the margin to BoxRight across the pane,
	// its top and bottom edges just outside the pane, where the window shows them.
	CRect CardRect() const;

private:
	int ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) override;
	void CanvasMouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint point, const SceneHit* hit) override;
	COLORREF CanvasBackground(CanvasPane& pane) override;
	COLORREF CanvasThumbColor(CanvasPane& pane) override;
	void CanvasPlaced(CanvasPane& pane) override;
	void CanvasOverlay(CanvasPane& pane, CDCHandle dc) override;
	bool CanvasShape(CanvasPane& pane, CRgn& inside) override;
	void CanvasTimer(CanvasPane& pane, UINT_PTR timer) override;
	int ComposeSummary(Scene& scene, CDCHandle dc, int top, int margin, int right);

	EditorHost* m_host = nullptr;
	CanvasPane m_pane;
	// Each cover that splits from the one above: its block, and where its picture and text lines start and end, for
	// "3 splits ›"; and the one it shows next.
	struct SplitPlace {
		size_t block;
		int top;
		int bottom;
	};
	std::vector<SplitPlace> m_splits;
	size_t m_nextSplit = 0;
	// The cover "3 splits ›" flashes, and the steps of the flash left (lit at 4 and 2).
	size_t m_flashBlock = SIZE_MAX;
	int m_flashSteps = 0;
	// Where each label row starts and how tall it is; m_showLabels asks the next layout to bring one into view
	// (CanvasPlaced).
	std::vector<int> m_labelTops;
	int m_labelRowHeight = 0;
	EditorPart m_seenPart = EditorPart::Header;
	bool m_showLabels = false;
	// Draws the panel's text: headers, cover lines, labels and tracks.
	TextPainter m_text;
	HeaderLineFonts m_headerFonts;
	// The covers as the panel shows them: the file's, else foobar2000's stub image, else nothing. A block known to have
	// neither is as tall as its info lines when the panel's setting says so.
	bool m_collapseMissingArt = false;
	std::unique_ptr<CoverCache> m_covers;
};

// "3 splits ›" over the right end of the preview's card: a press shows the next place the covers split. Hidden while none
// does.
class SplitsButton : private CanvasPane::Owner {
public:
	void Create(HWND parent, EditorHost* host, PresetPreviewPane* preview);
	// Its right edge at right and its top at top on the parent, as wide as its text.
	void Place(int right, int top);
	void PaletteChanged();
	HWND Window() const { return m_pane.m_hWnd; }

private:
	std::wstring Text() const;
	int ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) override;
	void CanvasMouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint point, const SceneHit* hit) override;
	COLORREF CanvasBackground(CanvasPane& pane) override;
	void CanvasOverlay(CanvasPane& pane, CDCHandle dc) override;

	EditorHost* m_host = nullptr;
	PresetPreviewPane* m_preview = nullptr;
	CanvasPane m_pane;
};
