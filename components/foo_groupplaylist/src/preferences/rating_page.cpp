#include "stdafx.h"

// Preferences > Tools > GroupPlaylist > Ratings and likes: where ratings and likes are kept, the star colour, and how
// the Like column draws its hearts. Like the main page, it edits a copy that the panels show at once; Apply saves it.

#include <helpers/atl-misc.h>
#include <helpers/DarkMode.h>

#include "controls/ui_kit.h"
#include "view/panels.h"
#include "settings/preferences_pages.h"
#include "ratings/rating_store.h"
#include "resource.h"
#include "language/ui_language.h"
#include "settings/view_settings.h"
#include "settings/view_settings_fields.h"

namespace {

// The page's part of the view settings (SettingsPage::Ratings), and where ratings and where likes are kept.
struct RatingValues {
	RatingStorage storage = RatingStorage::Statistics;
	LikeStorage likes = LikeStorage::Store;
	PageViewSettings<SettingsPage::Ratings> view;

	bool operator==(const RatingValues& other) const {
		return storage == other.storage && likes == other.likes && view == other.view;
	}

	static RatingValues From(const ViewSettings& view, RatingStorage storage, LikeStorage likes) { return { storage, likes, { view } }; }

	void CopyTo(ViewSettings& to) const { view.CopyTo(to); }
};

// The rating choices in the order the list shows them, the same order as the like choices. RatingStorage's own numbers are
// saved settings, so they cannot follow this order.
constexpr RatingStorage kRatingChoices[] = { RatingStorage::Statistics, RatingStorage::FileTags, RatingStorage::Both };

int RatingChoiceOf(RatingStorage storage) {
	for (int index = 0; index < static_cast<int>(std::size(kRatingChoices)); ++index) {
		if (kRatingChoices[index] == storage) return index;
	}
	return 0;
}

RatingValues SavedRatingValues() {
	return RatingValues::From(LoadViewSettings(), GetRatingStorage(), GetLikeStorage());
}

class RatingDialog : public CDialogImpl<RatingDialog>, public preferences_page_instance {
public:
	enum { IDD = IDD_RATING_PAGE };

	explicit RatingDialog(preferences_page_callback::ptr callback) : m_callback(callback), m_values(SavedRatingValues()) { s_open = this; }
	~RatingDialog() { if (s_open == this) s_open = nullptr; }

	static RatingDialog* s_open;

	ViewSettings WithEdits(ViewSettings view) const {
		if (m_previewing) m_values.CopyTo(view);
		return view;
	}

	// Settings were imported: the page shows them and drops its edits.
	void ReloadSaved() {
		m_values = SavedRatingValues();
		if (m_hWnd) ShowValues();
		m_callback->on_state_changed();
	}

	t_uint32 get_state() override {
		t_uint32 state = preferences_state::resettable | preferences_state::dark_mode_supported;
		if (!(m_values == SavedRatingValues())) state |= preferences_state::changed;
		return state;
	}

	// Only this page's part is saved; the other pages' unapplied edits stay unapplied and still show.
	void apply() override {
		if (m_values.storage != GetRatingStorage() || m_values.likes != GetLikeStorage()) ApplyRatingStorage(m_values.storage, m_values.likes);
		ViewSettings view = LoadViewSettings();
		m_values.CopyTo(view);
		ApplyViewSettings(view);
		m_callback->on_state_changed();
	}

	void reset() override {
		RatingValues defaults = RatingValues::From(DefaultViewSettings(), RatingStorage::Statistics, LikeStorage::Store);
		m_values = defaults;
		ShowValues();
		ShowPreferencesPreview();
		m_callback->on_state_changed();
	}

	BEGIN_MSG_MAP_EX(RatingDialog)
		MSG_WM_INITDIALOG(OnInitDialog)
		MSG_WM_DESTROY(OnDestroy)
		MSG_WM_DRAWITEM(OnDrawItem)
		COMMAND_HANDLER_EX(IDC_PREF_RATING, CBN_SELCHANGE, OnStorageChanged)
		COMMAND_HANDLER_EX(IDC_PREF_LIKE_STORAGE, CBN_SELCHANGE, OnStorageChanged)
		COMMAND_ID_HANDLER_EX(IDC_PREF_STAR_COLOR_CUSTOM, OnOwnStarColor)
		COMMAND_RANGE_HANDLER_EX(IDC_LIKE_LOOK_EMOJI, IDC_LIKE_LOOK_OWN_COLOR, OnHeartLook)
		COMMAND_ID_HANDLER_EX(IDC_PREF_STAR_COLOR, OnChooseColor)
		COMMAND_ID_HANDLER_EX(IDC_LIKE_COLOR, OnChooseColor)
	END_MSG_MAP()

private:
	BOOL OnInitDialog(CWindow, LPARAM) {
		m_dark.AddDialogWithControls(*this);
		m_texts.Translate(*this, [this] {
			FillChoices();
			ShowValues();
		});
		FillChoices();
		ShowValues();
		m_previewing = true;
		return FALSE;
	}

	void FillChoices() {
		// The order of kRatingChoices: the store first, then file tags, then both, as for likes. Without Playback
		// Statistics ratings use the file tags whatever is picked (rating_store.h), and the first choice says why.
		CComboBox storage(GetDlgItem(IDC_PREF_RATING));
		storage.ResetContent();
		storage.AddString(TrW(IsPlaybackStatisticsInstalled() ? "Playback Statistics" : "Playback Statistics (not installed)").c_str());
		storage.AddString(TrW("File tags").c_str());
		storage.AddString(TrW("Both").c_str());
		// Likes have their own choice: Playback Statistics has none. The order follows LikeStorage.
		CComboBox likes(GetDlgItem(IDC_PREF_LIKE_STORAGE));
		likes.ResetContent();
		likes.AddString(TrW("GroupPlaylist store").c_str());
		likes.AddString(TrW("File tags").c_str());
		likes.AddString(TrW("Both").c_str());
	}

	// Not applied: the panels show the saved settings again.
	void OnDestroy() {
		const bool edited = !(m_values == SavedRatingValues());
		m_previewing = false;
		if (edited) ShowPreferencesPreview();
		SetMsgHandled(FALSE);
	}

	void ShowValues() {
		CComboBox(GetDlgItem(IDC_PREF_RATING)).SetCurSel(RatingChoiceOf(m_values.storage));
		CComboBox(GetDlgItem(IDC_PREF_LIKE_STORAGE)).SetCurSel(static_cast<int>(m_values.likes));
		CheckDlgButton(IDC_PREF_STAR_COLOR_CUSTOM, m_values.view.fields.customStarColor ? BST_CHECKED : BST_UNCHECKED);
		CheckRadioButton(IDC_LIKE_LOOK_EMOJI, IDC_LIKE_LOOK_OWN_COLOR, IDC_LIKE_LOOK_EMOJI + static_cast<int>(ShownHeartLook()));
		ShowEnabled();
	}

	HeartLook ShownHeartLook() const { return HeartLookOf(m_values.view.fields.likeStyle, m_values.view.fields.customLikeColor); }

	void ShowEnabled() {
		GetDlgItem(IDC_PREF_STAR_COLOR).EnableWindow(m_values.view.fields.customStarColor);
		GetDlgItem(IDC_LIKE_COLOR).EnableWindow(ShownHeartLook() == HeartLook::OwnColour);
		GetDlgItem(IDC_PREF_STAR_SWATCH).Invalidate();
		GetDlgItem(IDC_LIKE_SWATCH).Invalidate();
	}

	void Changed() {
		ShowEnabled();
		ShowPreferencesPreview();
		m_callback->on_state_changed();
	}

	// Where ratings and likes are kept changes the columns' patterns, so it waits for Apply.
	void OnStorageChanged(UINT, int id, CWindow) {
		const int index = CComboBox(GetDlgItem(id)).GetCurSel();
		if (index >= 0 && index < static_cast<int>(std::size(kRatingChoices)) && id == IDC_PREF_RATING) m_values.storage = kRatingChoices[index];
		if (index >= 0 && id == IDC_PREF_LIKE_STORAGE) m_values.likes = static_cast<LikeStorage>(index);
		m_callback->on_state_changed();
	}

	void OnOwnStarColor(UINT, int id, CWindow) {
		m_values.view.fields.customStarColor = IsDlgButtonChecked(id) == BST_CHECKED;
		Changed();
	}

	void OnHeartLook(UINT, int id, CWindow) {
		PickHeartLook(static_cast<HeartLook>(id - IDC_LIKE_LOOK_EMOJI), m_values.view.fields.likeStyle, m_values.view.fields.customLikeColor);
		Changed();
	}

	void OnChooseColor(UINT, int id, CWindow) {
		COLORREF& color = id == IDC_PREF_STAR_COLOR ? m_values.view.fields.starColor : m_values.view.fields.likeColor;
		static COLORREF customColors[16] = {};
		CHOOSECOLORW dialog = { sizeof(dialog) };
		dialog.hwndOwner = m_hWnd;
		dialog.rgbResult = color;
		dialog.lpCustColors = customColors;
		dialog.Flags = CC_RGBINIT | CC_FULLOPEN;
		if (!ChooseColorW(&dialog)) return;
		color = dialog.rgbResult;
		Changed();
	}

	// The stars' swatch shows the colour in use, foobar2000's highlight colour without their own. The heart's shows its own
	// colour, faded while another look is picked. It is not disabled: libPPUI draws a disabled static control itself in
	// dark mode, and never asks for this.
	void OnDrawItem(int id, LPDRAWITEMSTRUCT item) {
		if (id != IDC_PREF_STAR_SWATCH && id != IDC_LIKE_SWATCH) {
			SetMsgHandled(FALSE);
			return;
		}
		const COLORREF star = m_values.view.fields.customStarColor ? m_values.view.fields.starColor : FoobarHighlightColor();
		const COLORREF color = id == IDC_PREF_STAR_SWATCH ? star : m_values.view.fields.likeColor;
		const bool faded = id == IDC_LIKE_SWATCH && ShownHeartLook() != HeartLook::OwnColour;
		const double share = faded ? kDisabledShare : 1.0;
		const COLORREF behind = DialogTextBackground(item->hwndItem);
		CDCHandle dc(item->hDC);
		dc.FillSolidRect(&item->rcItem, BlendColor(RGB(128, 128, 128), behind, share));
		CRect inside(item->rcItem);
		inside.DeflateRect(1, 1);
		dc.FillSolidRect(inside, BlendColor(color, behind, share));
	}

	const preferences_page_callback::ptr m_callback;
	RatingValues m_values;
	bool m_previewing = false;
	fb2k::CDarkModeHooks m_dark;
	DialogTexts m_texts;
};

RatingDialog* RatingDialog::s_open = nullptr;

class RatingPage : public preferences_page_impl<RatingDialog> {
public:
	const char* get_name() override { return Tr("Ratings and likes"); }
	GUID get_guid() override { return guid_rating_page; }
	GUID get_parent_guid() override { return guid_preferences_page; }
};

preferences_page_factory_t<RatingPage> g_ratingPageFactory;

} // namespace

ViewSettings WithRatingPageEdits(const ViewSettings& view) {
	return RatingDialog::s_open ? RatingDialog::s_open->WithEdits(view) : view;
}

void ReloadRatingPage() {
	if (RatingDialog::s_open) RatingDialog::s_open->ReloadSaved();
}
