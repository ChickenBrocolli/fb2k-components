#pragma once

#include <helpers/atl-misc.h>
#include <helpers/DarkMode.h>

#include "columns/column_store.h"
#include "controls/canvas_pane.h"
#include "controls/checked_list.h"
#include "controls/link_button.h"
#include "controls/ui_kit.h"
#include "controls/ui_spacing.h"
#include "language/ui_language.h"
#include "preset_editor/chip_editor.h"
#include "preset_editor/pattern_tools.h"
#include "resource.h"
#include "text/text_painter.h"

// The Columns page of the Preferences. The list of columns, its buttons and what the page saves are in columns_page.cpp,
// the selected column's pattern (its box, the field buttons and the preview) in columns_page_pattern.cpp.
class ColumnsDialog : public CDialogImpl<ColumnsDialog>, public preferences_page_instance, private CanvasPane::Owner, private ChipEditor::Host, private ui_config_callback_impl {
public:
	enum { IDD = IDD_COLUMNS_PAGE };

	explicit ColumnsDialog(preferences_page_callback::ptr callback);
	~ColumnsDialog() { if (s_open == this) s_open = nullptr; }

	static ColumnsDialog* s_open;

	void ReloadSaved();
	t_uint32 get_state() override;
	void apply() override;
	void reset() override;

	BEGIN_MSG_MAP_EX(ColumnsDialog)
		MSG_WM_INITDIALOG(OnInitDialog)
		MSG_WM_DESTROY(OnDestroy)
		MSG_WM_DRAWITEM(OnDrawItem)
		MSG_WM_LBUTTONDOWN(OnLButtonDown)
		NOTIFY_HANDLER_EX(IDC_COLUMN_LIST, LVN_ITEMCHANGED, OnListChanged)
		COMMAND_HANDLER_EX(IDC_COLUMN_NAME, EN_CHANGE, OnFieldChanged)
		COMMAND_HANDLER_EX(IDC_COLUMN_ALIGN, CBN_SELCHANGE, OnFieldChanged)
		COMMAND_ID_HANDLER_EX(IDC_COLUMN_NEW, OnNew)
		COMMAND_ID_HANDLER_EX(IDC_COLUMN_DUPLICATE, OnDuplicate)
		COMMAND_ID_HANDLER_EX(IDC_COLUMN_DELETE, OnDelete)
		COMMAND_ID_HANDLER_EX(IDC_COLUMN_RESTORE, OnRestore)
		COMMAND_ID_HANDLER_EX(IDC_COLUMN_UP, OnMove)
		COMMAND_ID_HANDLER_EX(IDC_COLUMN_DOWN, OnMove)
		COMMAND_ID_HANDLER_EX(IDC_COLUMN_CODE, OnCode)
		COMMAND_ID_HANDLER_EX(IDC_COLUMN_SYNTAX, OnSyntaxHelp)
	END_MSG_MAP()

private:
	struct Row {
		ColumnDef def;
		// The name the column had when it was last saved. Empty for a column added on this page.
		std::string originalName;
		// Set when the row is made and kept while the user types a name, which may for a moment be a built-in one.
		bool builtIn = false;
	};

	// The rows of the list, and the columns they stand for.
	void SetRows(const std::vector<ColumnDef>& defs);
	bool IsBuiltIn(int index) const { return index >= 0 && index < static_cast<int>(m_rows.size()) && m_rows[index].builtIn; }
	std::vector<int> CustomRows() const;
	int FirstCustomRowOr(int fallback) const;
	std::vector<ColumnDef> CustomColumns() const;
	std::vector<ColumnDef> BuiltInRows() const;
	std::vector<BuiltInColumnEdit> BuiltInEdits() const { return BuiltInEditsFrom(BuiltInColumnDefs(), BuiltInRows()); }
	std::vector<std::string> Order() const;
	ColumnDef OriginalBuiltIn(int index) const;
	bool IsEditedRow(int index) const;
	std::string KindText(int index) const;
	std::vector<std::string> HiddenBuiltIns() const;
	std::vector<std::pair<std::string, std::string>> Renames() const;

	// The page and its pattern editor.
	BOOL OnInitDialog(CWindow, LPARAM);
	void CreatePatternEditor();
	// The mark on the Code button and its tip: the template has no text for it.
	void ShowCodeButton();
	static std::vector<std::wstring> ListTitles();
	void FillAlignments();
	void TipsTakePalette();
	void OnDestroy();
	void OnLButtonDown(UINT, CPoint);

	// The dark mode was switched while the page is open: what it draws itself takes the new colours.
	void ui_fonts_changed() override {}
	void ui_colors_changed() override;
	CRect PatternPlace() const;
	int PatternInset() const { return m_fonts.Px(spacing::kRadius); }

	// ChipEditor::Host. The lines are the rows of the list.
	const UiPalette& Palette() override { return m_palette; }
	const UiFonts& Fonts() override { return m_fonts; }
	size_t PickedLine() override { return PatternEditable() ? static_cast<size_t>(m_shown) : SIZE_MAX; }
	std::optional<size_t>& PickedChip() override { return m_pickedChip; }
	bool PickedInCode() override { return m_inCode; }
	std::string* PatternOf(size_t line) override { return line < m_rows.size() ? &m_rows[line].def.pattern : nullptr; }
	void ChipsChanged(bool) override { PatternChanged(); }
	void ChipPicked() override { m_chipPane.Relayout(); }
	void ChipsPutIn(size_t, std::optional<size_t> chip) override;
	void InsertCode(const std::string& code) override;
	void PopupFocusMoved() override { BoxFocusMoved(); }

	// CanvasPane::Owner, for the box of the pattern and for the field buttons.
	int ComposeCanvas(CanvasPane& pane, Scene& scene, CDCHandle dc, int width) override;
	int ComposePattern(Scene& scene, CDCHandle dc, int width);
	int ComposeFields(Scene& scene, CDCHandle dc, int width);
	void CanvasMouse(CanvasPane& pane, CanvasPane::Mouse event, CPoint point, const SceneHit* hit) override;
	COLORREF CanvasBackground(CanvasPane& pane) override { return &pane == &m_fieldPane ? DialogTextBackground(GetDlgItem(IDC_COLUMN_BOX)) : m_palette.box; }
	COLORREF CanvasThumbColor(CanvasPane&) override { return m_palette.faint; }
	void CanvasPlaced(CanvasPane& pane) override;
	void CanvasCommand(CanvasPane&, UINT code, int, HWND control) override;
	void CanvasFocusMoved(CanvasPane& pane) override;
	HBRUSH CanvasChildColors(CanvasPane&, HDC dc, HWND) override { return m_chips.EditColors(dc); }

	// The selected column's pattern (columns_page_pattern.cpp).
	void BoxFocusMoved();
	void FinishEdits();
	bool PatternEditable() const;
	void OnCode(UINT, int, CWindow);
	void ShowPattern();
	void PatternChanged();
	void UpdatePreview();
	void DrawPatternBox(const DRAWITEMSTRUCT& item);
	void OnDrawItem(int id, LPDRAWITEMSTRUCT item);

	// The list and the fields beside it.
	void RowChanged(int index);
	void ShowControl(CWindow control, bool show);
	bool IsClickRow(int index) const;
	void FillList(int select);
	int SelectedIndex() const;
	void LoadFields();
	LRESULT OnListChanged(LPNMHDR header);
	void OnFieldChanged(UINT, int id, CWindow);
	std::string UnusedName(const std::string& base) const;
	void InsertCustom(ColumnDef def);
	void OnNew(UINT, int, CWindow);
	void OnDuplicate(UINT, int, CWindow);
	void OnRestore(UINT, int, CWindow);
	void OnDelete(UINT, int, CWindow);
	void OnMove(UINT, int id, CWindow);
	void OnSyntaxHelp(UINT, int, CWindow);
	bool CheckNames();

	const preferences_page_callback::ptr m_callback;
	const std::vector<std::string> m_reservedNames;
	std::vector<Row> m_rows;
	CheckedList m_list;
	// The row whose column the fields show; -1 for none. The list may have selected another already (OnListChanged).
	int m_shown = -1;
	// The selected chip of its pattern, and whether the { } button is down: patterns are edited as code.
	std::optional<size_t> m_pickedChip;
	bool m_inCode = false;
	// True while the page itself writes to the fields, so those writes are not read back as edits.
	bool m_loadingFields = false;
	bool m_boxFocused = false;
	// Reset page unlocks every column's width (the lock is set in the header menu, not here).
	bool m_unlockWidths = false;
	UiPalette m_palette = MakeUiPalette(false);
	UiFonts m_fonts;
	fb2k::CDarkModeHooks m_dark;
	SyntaxLink m_syntaxLink;
	DialogTexts m_texts;
	// Inside the edge of IDC_COLUMN_BOX: the chips, or the code in its edit box.
	CanvasPane m_chipPane;
	CEdit m_code;
	// The field buttons, on the place of IDC_COLUMN_FIELDS.
	CanvasPane m_fieldPane;
	ChipEditor m_chips{ m_chipPane, *this };
	CToolTipCtrl m_codeTip;
	TextPainter m_previewPainter;
	PreviewTrackWatcher m_previewWatcher{ [this] { if (m_hWnd) UpdatePreview(); } };
};
