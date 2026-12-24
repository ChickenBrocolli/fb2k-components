#pragma once

#include <functional>
#include <string>
#include <vector>

// Drawing for windows the component paints itself, such as the preset editor: the colours of the editor mock-up
// (docs/foo_groupplaylist/mockups/README.md) in light and dark mode, its fonts at the window's DPI, rounded boxes,
// buttons and chips, and a scene that lays out, draws and hit-tests from one pass.

COLORREF BlendColor(COLORREF a, COLORREF b, double shareOfA);
// What is switched off keeps this share of its colour; the rest is what is behind it.
constexpr double kDisabledShare = 0.4;

struct UiPalette {
	COLORREF page, box, border, text, muted;
	// The three parts of a preset: group header (blue), cover (purple), label (green).
	COLORREF header, cover, label;
	// What is ticked, the tab in use, and a link on a dark page: one blue, whichever part it is in.
	COLORREF accent;
	// Chips are grey, so the three colours keep meaning the three parts; a selected chip has a dark ring.
	COLORREF fieldChip, fieldChipBorder, textChip, textChipBorder, codeChip, codeChipBorder, chipSelected;
	// Orange: a chip picked out, the band where a cover splits, a field that differs per track.
	COLORREF highlight, bandBorder, bandFill, perTrackFill;
	// How dark a shadow is at its darkest, 0 to 255: deeper on a dark page, where a light one does not show.
	int shadowAlpha;
	// buttonPressed: a button held down with the pointer on it (PressState), darker than hot.
	COLORREF button, buttonHot, buttonPressed, buttonBorder, buttonOn, buttonOnBorder;
	COLORREF danger;
	// Grey for what is drawn faintly: grip dots and the thin scroll bar. Lighter in dark mode, where a faint grey on the dark
	// box does not show.
	COLORREF faint;
	// The edge of an unticked box that can be pressed: as strong as a Windows check box's, so that it stands apart from one
	// that cannot be pressed, which has the border grey.
	COLORREF tickBorder;
	// The × that takes a chip or a row away: one neutral grey everywhere.
	COLORREF cross;
	// A line switched off (an unticked cover line in the Code view): its box and its text.
	COLORREF offFill, offText;
	// The field buttons at the bottom of the edit card: a shade off the box.
	COLORREF dock;
	bool dark = false;
	// A part's colour mixed into the box, for the parts picked out.
	COLORREF Tint(COLORREF color) const { return BlendColor(color, box, 0.14); }
	// The text of what is switched off, on fill: a disabled button's, the hint in an empty name box.
	COLORREF DisabledText(COLORREF fill) const { return BlendColor(text, fill, kDisabledShare); }
};

UiPalette MakeUiPalette(bool dark);

// foobar2000's highlight colour (Default UI colours): what the group headers, labels and stars take without a colour
// of their own.
COLORREF FoobarHighlightColor();

// The text font of a window at its DPI, and the faces made from it.
struct UiFonts {
	UiFonts() = default;
	// The fonts are owned: a copy would delete them when it goes, and text would fall back to the bold system font.
	UiFonts(const UiFonts&) = delete;
	UiFonts& operator=(const UiFonts&) = delete;
	// The window's own text, and faces made from it.
	CFont normal, bold, caption;
	// Pattern text, in a fixed-pitch face at the text font's size.
	CFont code;
	int lineHeight = 16;
	// Text that shows what a panel shows, in the panel's fonts: tracks, the first info line and group headers.
	CFont track, trackBold, header;
	// Windows' icon font (Segoe Fluent Icons, or Segoe MDL2 Assets before Windows 11); null where it has neither (Wine).
	CFont icons;
	static constexpr const wchar_t* kBlocksIcon = L"\xECA5";
	static constexpr const wchar_t* kCodeIcon = L"\xE943";
	// Whether the icon font draws both view icons, Visual (blocks) and Code. Without one, both show as words alone.
	bool viewIcons = false;
	int trackLineHeight = 16;
	int headerLineHeight = 20;
	// One device pixel of the mock-up at the window's DPI.
	double scale = 1.0;
	// text: the font of the window's own text, such as a dialog's; Windows' message font without one.
	void Create(HWND window, const LOGFONTW& panelTrack, const LOGFONTW& panelHeader, HFONT text = nullptr);
	int Px(double pixels) const { return static_cast<int>(pixels * scale + 0.5); }
};

// The colour a dialog has behind a text control of its own, light or dark (WM_CTLCOLORSTATIC, which the dark mode hooks
// answer).
COLORREF DialogTextBackground(HWND control);

int TextWidth(CDCHandle dc, HFONT font, const std::wstring& text);
int WrappedTextHeight(CDCHandle dc, HFONT font, const std::wstring& text, int width);
void DrawTextIn(CDCHandle dc, HFONT font, COLORREF color, const std::wstring& text, CRect rect, UINT format);
void FillRoundRect(CDCHandle dc, const CRect& rect, int radius, COLORREF fill, COLORREF border, bool dashed = false, int borderWidth = 1);
// A check mark of two lines in the square, drawn the same everywhere rather than as a letter some fonts lack.
void DrawCheckMark(CDCHandle dc, const CRect& square, COLORREF color, int thickness);
// Washes rect with color at alpha (0 to 255) over what is drawn there, such as a chip faded while it is dragged.
void FadeRect(CDCHandle dc, const CRect& rect, COLORREF color, int alpha);
// A soft shadow around and a little below rect, darkening what is already drawn there, size pixels wide, alpha at its
// darkest (UiPalette::shadowAlpha).
void DrawShadow(CDCHandle dc, const CRect& rect, int size, int alpha);

enum class UiButtonLook { Normal, On, Dashed };
// pressed: held down with the pointer on it (PressState).
void DrawUiButton(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& rect, const std::wstring& text,
                  UiButtonLook look, bool hot, bool enabled, HFONT font = nullptr, bool pressed = false);
// A × of two strokes, centred in rect, size pixels across. Drawn rather than a letter: ClearType gives a small × coloured
// fringes.
void DrawCross(CDCHandle dc, const CRect& rect, int size, COLORREF color, int thickness);
// The button that takes a row away: a button with a grey ×.
void DrawRemoveButton(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& rect, bool hot, bool pressed = false);
// A small triangle pointing down, centred in rect, width pixels wide, drawn rather than a letter: a chip or button that
// opens a menu.
void DrawDownTriangle(CDCHandle dc, const CRect& rect, int width, COLORREF color);

// PerTrack: a field whose value differs per track where that splits, in pale orange with an orange border. Only text
// has a dashed border, and fixed-pitch letters.
enum class UiChipLook { Field, Text, Code, PerTrack };
// A piece of a chip's label; muted text in the muted colour. A slot is an empty dashed box of that width inside the
// chip, where an edit box goes (a text chip's text, typed in the chip itself).
struct UiChipPart {
	std::wstring text;
	bool muted = false;
	int slot = 0;
};
// A rounded rectangle with a grip of six dots on the left, the label, and a ×. hot darkens the grip; off pales the chip.
void DrawUiChip(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& rect, const std::vector<UiChipPart>& parts,
                UiChipLook look, bool selected, bool hot, bool removeHot, bool off = false);
// The width of a chip with this label, its grip and × included, and where its × is.
int UiChipWidth(CDCHandle dc, const UiFonts& fonts, const std::vector<UiChipPart>& parts, UiChipLook look);
int UiChipHeight(const UiFonts& fonts);
// Where each part of a chip at rect goes; a slot's place is its dashed box. In a chip narrower than its label
// (UiChipWidth) the slot gives up the difference, so the × stays clear of it.
std::vector<CRect> UiChipPartPlaces(CDCHandle dc, const UiFonts& fonts, const CRect& rect, const std::vector<UiChipPart>& parts, UiChipLook look);
CRect UiChipRemoveRect(const UiFonts& fonts, const CRect& chip);
// A field or separator of the field buttons, drawn as a chip of a line without its ×: the grip and the label, greyed
// when it does nothing.
void DrawUiPaletteChip(CDCHandle dc, const UiPalette& palette, const UiFonts& fonts, const CRect& rect, const std::wstring& text, UiChipLook look,
                       bool hot, bool enabled);
int UiPaletteChipWidth(CDCHandle dc, const UiFonts& fonts, const std::wstring& text, UiChipLook look);

// What one pass of a pane's layout made: the drawing, and the places a click means something.
struct SceneHit {
	CRect rect;
	int action = 0;
	size_t a = 0;
	size_t b = 0;
	bool enabled = true;
	// Shown while the mouse rests on it, enabled or not; may have several lines. A delayed tip waits the hover time of
	// Windows' tooltips, the others show at once.
	std::wstring tip;
	bool tipDelayed = false;
};

class Scene {
public:
	void Clear() {
		m_draws.clear();
		m_hits.clear();
	}
	void Draw(std::function<void(CDCHandle)> draw) { m_draws.push_back(std::move(draw)); }
	void Hit(const CRect& rect, int action, size_t a = 0, size_t b = 0, bool enabled = true, std::wstring tip = {}, bool tipDelayed = false) {
		m_hits.push_back({ rect, action, a, b, enabled, std::move(tip), tipDelayed });
	}
	// The last hit added at the point: what is drawn last lies on top.
	const SceneHit* HitAt(CPoint point) const {
		for (auto hit = m_hits.rbegin(); hit != m_hits.rend(); ++hit) {
			if (hit->rect.PtInRect(point)) return &*hit;
		}
		return nullptr;
	}
	// Adds what another scene made, drawn after this one's and lying on top.
	void Append(const Scene& other) {
		m_draws.insert(m_draws.end(), other.m_draws.begin(), other.m_draws.end());
		m_hits.insert(m_hits.end(), other.m_hits.begin(), other.m_hits.end());
	}
	void Paint(CDCHandle dc) const {
		for (const auto& draw : m_draws) draw(dc);
	}

private:
	std::vector<std::function<void(CDCHandle)>> m_draws;
	std::vector<SceneHit> m_hits;
};
