#pragma once

#include <string>
#include <vector>

#include "controls/canvas_pane.h"
#include "preset_editor/preset_editor_edit.h"

// "Sort order" at the right end of the editor's top bar: the order "Sort playlist by this preset" uses, as a chip. A press
// on it opens a small editor under it (PresetEditPane as a popup), which a press outside it or Esc closes.
class SortBar : private CanvasPane::Owner {
public:
	void Create(HWND parent, EditorHost* host);
	// Lays the bar out, its right edge at right, from top to bottom on the parent, its left edge not left of leftmost:
	// the chip gets narrower.
	void Place(int right, int top, int bottom, int leftmost);
	// The pattern or the open line changed.
	void Relayout();
	void PaletteChanged();
	HWND Window() const { return m_pane.m_hWnd; }
	HWND EditorWindow() const { return m_editor.Window(); }
	PresetEditPane& Editor() { return m_editor; }
	std::vector<HWND> EditBoxes() const { return m_editor.EditBoxes(); }

	bool EditorOpen() const;
	void CloseEditor();
	// Whether a press at point, on the screen, is outside the bar, its editor and the popup of the editor's chip.
	bool OutsideOf(CPoint point) const;

private:
	int ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) override;
	void CanvasMouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint point, const SceneHit* hit) override;
	COLORREF CanvasBackground(CanvasPane& pane) override;
	void CanvasOverlay(CanvasPane& pane, CDCHandle dc) override;

	size_t SortLine() const;
	// The bar's width for what it shows.
	int Width(CDCHandle dc) const;
	void OpenEditor();
	void PlaceEditor();

	EditorHost* m_host = nullptr;
	CanvasPane m_pane;
	// The chip where the last layout put it, on the bar.
	CRect m_chip;
	// The small editor, and the line open (or the Image row selected) before it opened.
	PresetEditPane m_editor;
	size_t m_lineBefore = SIZE_MAX;
	bool m_imageBefore = false;
};
