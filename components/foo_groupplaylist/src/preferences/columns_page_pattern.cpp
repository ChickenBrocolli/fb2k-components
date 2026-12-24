#include "stdafx.h"

#include "preferences/columns_page.h"

#include "preset_editor/chip_parts.h"

// The Columns page's pattern editor: the box with the selected column's chips or code, the field buttons under it, and
// the preview.

namespace {

// The field buttons, by group. The other fields are under "More fields...".
struct FieldRow {
	const char* name;
	std::vector<const char*> fields;
};
const std::vector<FieldRow>& FieldRows() {
	static const std::vector<FieldRow> rows = {
		{ "Track", // ui-text
		  { "tracknumber", "title", "artist", "length" } },
		{ "Album", // ui-text
		  { "album artist", "album", "date", "genre" } },
		{ "Quality", // ui-text
		  { "codec", "samplerate", "bitrate" } },
	};
	return rows;
}
constexpr const char* kSeparators[] = { " \xC2\xB7 ", " - ", " / ", " " };

} // namespace

void ColumnsDialog::CreatePatternEditor() {
	m_palette = MakeUiPalette(m_dark.IsDark());
	LOGFONTW font = {};
	::GetObjectW(GetFont(), sizeof(font), &font);
	m_fonts.Create(m_hWnd, font, font, GetFont());

	m_chipPane.Create(m_hWnd, this, false);
	CRect none;
	m_code.Create(m_chipPane, none, nullptr, WS_CHILD | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL, 0, 1);
	m_code.SetFont(m_fonts.code);
	m_chips.Create(m_hWnd, { .ownsKeys = true });
	m_fieldPane.Create(m_hWnd, this, false);

	// Tab goes from the alignment to the box's edit controls, then to the { } button.
	m_chipPane.SetWindowPos(GetDlgItem(IDC_COLUMN_ALIGN), PatternPlace(), SWP_NOACTIVATE);
	CRect fields;
	GetDlgItem(IDC_COLUMN_FIELDS).GetWindowRect(fields);
	ScreenToClient(fields);
	m_fieldPane.SetWindowPos(GetDlgItem(IDC_COLUMN_RESTORE), fields, SWP_NOACTIVATE);

	m_codeTip.Create(m_hWnd, nullptr, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, WS_EX_TOPMOST);
	TOOLINFO tool = { sizeof(tool), TTF_SUBCLASS | TTF_IDISHWND, m_hWnd, reinterpret_cast<UINT_PTR>(GetDlgItem(IDC_COLUMN_CODE).m_hWnd) };
	tool.lpszText = LPSTR_TEXTCALLBACK;
	m_codeTip.AddTool(&tool);
	ShowCodeButton();

	for (const HWND pane : { m_chipPane.m_hWnd, m_fieldPane.m_hWnd, m_chips.PopupWindow() }) m_dark.AddGeneric(pane);
	m_dark.AddEditBox(m_code);
	for (const HWND edit : m_chips.EditBoxes()) m_dark.AddEditBox(edit);
	TipsTakePalette();
}

void ColumnsDialog::ShowCodeButton() {
	CButton code(GetDlgItem(IDC_COLUMN_CODE));
	const std::wstring mark = chip_parts::CodeMark(m_fonts);
	if (!mark.empty()) code.SetFont(chip_parts::MarkFont(m_fonts));
	code.SetWindowText(mark.empty() ? L"{ }" : mark.c_str());
	m_codeTip.UpdateTipText(TrW("Edit as code").c_str(), m_hWnd, reinterpret_cast<UINT_PTR>(code.m_hWnd));
}

void ColumnsDialog::TipsTakePalette() {
	const CanvasPane::TipLook look = chip_parts::EditorTipLook(m_fonts, m_palette);
	m_chipPane.SetTipLook(look);
	m_fieldPane.SetTipLook(look);
	DarkMode::ApplyDarkThemeCtrl(m_codeTip, m_palette.dark);
}

void ColumnsDialog::ui_colors_changed() {
	if (!m_hWnd || fb2k::isDarkMode() == m_palette.dark) return;
	m_palette = MakeUiPalette(fb2k::isDarkMode());
	TipsTakePalette();
	m_chips.PaletteChanged();
	m_chips.RelayoutPopup();
	m_chipPane.Relayout();
	m_fieldPane.Relayout();
	RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

// The pattern's box within its edge, which the page draws (IDC_COLUMN_BOX): clear of the rounded corners.
CRect ColumnsDialog::PatternPlace() const {
	CRect place;
	GetDlgItem(IDC_COLUMN_BOX).GetWindowRect(place);
	ScreenToClient(place);
	place.DeflateRect(PatternInset(), PatternInset());
	return place;
}

void ColumnsDialog::ChipsPutIn(size_t, std::optional<size_t> chip) {
	m_pickedChip = chip;
	PatternChanged();
	if (!chip) return;
	CRect place = m_chips.PickedPlace(*chip);
	place.InflateRect(0, m_fonts.Px(spacing::kChipAreaPad));
	m_chipPane.ScrollToShow(place);
}

void ColumnsDialog::InsertCode(const std::string& code) {
	m_code.SetFocus();
	m_code.ReplaceSel(Wide(code).c_str(), TRUE);
}

int ColumnsDialog::ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) {
	return &pane == &m_fieldPane ? ComposeFields(scene, dc, width) : ComposePattern(scene, dc, width);
}

int ColumnsDialog::ComposePattern(Scene& scene, CDCHandle dc, int width) {
	m_chips.BeginLayout();
	if (m_inCode || m_shown < 0) return m_chipPane.ClientHeight();
	// The box is the whole of IDC_COLUMN_BOX; the pane shows it from inside its edge.
	const int inset = PatternInset();
	ChipEditor::ChipBox box;
	box.line = static_cast<size_t>(m_shown);
	box.left = box.top = -inset;
	box.right = width + inset;
	box.minHeight = m_chipPane.ClientHeight() + 2 * inset;
	box.rightInset = CanvasPane::BarSpace();
	box.use = PatternEditable() ? ChipEditor::ChipBox::Use::Picked : ChipEditor::ChipBox::Use::Fixed;
	box.edgeWidth = 0;
	if (PatternEditable()) box.emptyHint = TrW("Click or drag a field here");
	return m_chips.ComposeChips(scene, dc, box) - inset;
}

int ColumnsDialog::ComposeFields(Scene& scene, CDCHandle dc, int width) {
	using Kind = ChipEditor::Item::Kind;
	const bool enabled = PatternEditable();
	std::vector<ChipEditor::ItemRow> rows;
	for (const FieldRow& fields : FieldRows()) {
		ChipEditor::ItemRow row{ TrW(fields.name), {} };
		for (const char* field : fields.fields) row.items.push_back({ Kind::Field, field, enabled });
		rows.push_back(std::move(row));
	}
	rows.back().items.push_back({ Kind::MoreFields, {}, enabled });
	ChipEditor::ItemRow text{ TrW("Separators"), {} };
	for (const char* separator : kSeparators) text.items.push_back({ Kind::Text, separator, enabled });
	text.items.push_back({ Kind::TypeText, {}, enabled && !m_inCode });
	rows.push_back(std::move(text));

	// The rows share the pane's height, and the buttons start where the pattern's box does.
	CRect box;
	GetDlgItem(IDC_COLUMN_BOX).GetWindowRect(box);
	m_fieldPane.ScreenToClient(box);
	ChipEditor::ItemLayout layout;
	layout.right = width;
	// A row's name longer than the dialog's label column ("Separators") moves the buttons of every row right of it.
	layout.labelWidth = box.left;
	for (const ChipEditor::ItemRow& row : rows) layout.labelWidth = (std::max)(layout.labelWidth, TextWidth(dc, m_fonts.normal, row.name) + m_fonts.Px(spacing::kFieldButtonGap));
	layout.gap = m_fonts.Px(spacing::kFieldButtonGap);
	const int count = static_cast<int>(rows.size());
	layout.rowHeight = (m_fieldPane.ClientHeight() - (count - 1) * layout.gap) / count;
	layout.wraps = false;
	layout.ground = DialogTextBackground(GetDlgItem(IDC_COLUMN_BOX));
	return m_chips.ComposeItems(scene, dc, m_fieldPane, layout, rows) - layout.gap;
}

void ColumnsDialog::CanvasMouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint point, const SceneHit* hit) {
	// A press beside the chips selects none, so the next field goes in at the end.
	if (event == CanvasPane::Mouse::Down && &pane == &m_chipPane && !hit && m_pickedChip) {
		m_pickedChip.reset();
		m_chipPane.Relayout();
	}
	m_chips.Mouse(pane, event, point, hit);
}

void ColumnsDialog::CanvasPlaced(CanvasPane& pane) {
	if (&pane != &m_chipPane || !m_code.m_hWnd) return;
	m_chips.LoadText();
	m_chips.Placed();
	// The code starts where the chips do.
	CRect place(0, 0, 0, 0);
	m_chipPane.GetClientRect(place);
	const int margin = m_fonts.Px(spacing::kChipAreaPad) - PatternInset();
	place.DeflateRect(margin, margin);
	m_chipPane.PlaceChild(m_code, place, m_inCode);
}

void ColumnsDialog::CanvasCommand(CanvasPane&, UINT code, int, HWND control) {
	if (m_chips.Command(code, control)) {
		if (code == EN_CHANGE) m_callback->on_state_changed();
		return;
	}
	if (control != m_code.m_hWnd || code != EN_CHANGE || m_loadingFields || !PatternEditable()) return;
	m_rows[m_shown].def.pattern = chip_parts::CodeBoxPattern(m_code);
	RowChanged(m_shown);
	UpdatePreview();
}

void ColumnsDialog::CanvasFocusMoved(CanvasPane& pane) {
	if (&pane == &m_chipPane) BoxFocusMoved();
}

// The pattern's box shows by its edge that it has the focus: its chips, the box in one, the code or a chip's popup.
void ColumnsDialog::BoxFocusMoved() {
	const bool focused = m_chipPane.HasFocus() || m_chips.PopupHasFocus();
	if (focused == m_boxFocused) return;
	m_boxFocused = focused;
	// Gone already when the page is destroyed with the focus in the box.
	if (CWindow box = GetDlgItem(IDC_COLUMN_BOX)) box.Invalidate();
}

// What is being typed in a chip goes in, and its popup closes. Before the list's rows change, or another is selected.
void ColumnsDialog::FinishEdits() {
	m_chips.EndChipText(true);
	m_chips.ClosePopup(true);
}

// Only text columns take a pattern: Duration draws the time played or left, and the Rating and Like columns' stars and
// heart come from code.
bool ColumnsDialog::PatternEditable() const {
	return m_shown >= 0 && m_shown < static_cast<int>(m_rows.size()) && TakesPattern(m_rows[m_shown].def.kind);
}

void ColumnsDialog::OnCode(UINT, int, CWindow) {
	FinishEdits();
	m_inCode = CButton(GetDlgItem(IDC_COLUMN_CODE)).GetCheck() == BST_CHECKED;
	ShowPattern();
}

// The shown row's pattern from its start, as chips with none selected, or as code with the cursor at its end.
void ColumnsDialog::ShowPattern() {
	m_pickedChip.reset();
	if (m_inCode) {
		const std::string* pattern = PatternOf(static_cast<size_t>(m_shown));
		pfc::vartoggle_t<bool> loading(m_loadingFields, true);
		m_code.SetWindowText(Wide(pattern ? *pattern : std::string()).c_str());
		m_code.SetReadOnly(!PatternEditable());
		const int end = m_code.GetWindowTextLength();
		m_code.SetSel(end, end);
	}
	m_chipPane.Relayout();
	m_chipPane.ScrollTo(0);
	m_fieldPane.Relayout();
	ShowControl(GetDlgItem(IDC_COLUMN_SYNTAX), m_inCode && !IsClickRow(m_shown));
}

void ColumnsDialog::PatternChanged() {
	RowChanged(m_shown);
	m_chipPane.Relayout();
	UpdatePreview();
}

void ColumnsDialog::UpdatePreview() {
	const std::string text = m_shown >= 0 && !IsClickRow(m_shown) ? DescribePatternPreview(m_rows[m_shown].def.pattern.c_str()) : std::string();
	uSetDlgItemText(m_hWnd, IDC_COLUMN_PREVIEW, text.c_str());
	GetDlgItem(IDC_COLUMN_PREVIEW).Invalidate();
}

// The edge and ground of the pattern's box; the pane within it draws the chips or holds the code.
void ColumnsDialog::DrawPatternBox(const DRAWITEMSTRUCT& item) {
	CDCHandle dc(item.hDC);
	const CRect box(item.rcItem);
	const bool focused = m_boxFocused && PatternEditable();
	const COLORREF edge = focused ? m_palette.header : m_palette.buttonBorder;
	const int width = focused ? m_fonts.Px(spacing::kFocusBorder) : 1;
	const int radius = m_fonts.Px(spacing::kRadius);
	CRect inside = box;
	inside.DeflateRect(width, width);
	dc.FillSolidRect(box, DialogTextBackground(GetDlgItem(IDC_COLUMN_BOX)));
	FillRoundRect(dc, box, radius, edge, edge);
	FillRoundRect(dc, inside, radius - width, m_palette.box, m_palette.box);
}

void ColumnsDialog::OnDrawItem(int id, LPDRAWITEMSTRUCT item) {
	if (id == IDC_COLUMN_BOX) {
		DrawPatternBox(*item);
		return;
	}
	if (id != IDC_COLUMN_PREVIEW) {
		SetMsgHandled(FALSE);
		return;
	}
	DrawPreviewText(m_hWnd, *item, m_previewPainter);
}
