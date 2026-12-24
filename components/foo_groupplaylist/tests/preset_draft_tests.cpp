#include "check.h"

#include <string>
#include <vector>

#include "groups/preset_draft.h"

namespace {

GroupPreset Named(const std::string& name) {
	GroupPreset preset = PlainGroupPreset();
	preset.name = name;
	return preset;
}

PresetDraft ThreeRows() {
	return DraftOf({ Named("A"), Named("B"), Named("C") }, 0);
}

std::vector<std::string> Names(const PresetDraft& draft) {
	std::vector<std::string> names;
	for (const PresetDraft::Row& row : draft.rows) names.push_back(row.preset.name);
	return names;
}

void ADraftStartsAsSaved() {
	const PresetDraft draft = DraftOf({ Named("A"), Named("B") }, 1);
	CHECK(Names(draft) == std::vector<std::string>({ "A", "B" }));
	CHECK(draft.selected == 1u);
	CHECK(draft.choices.empty());
	CHECK(DraftRenames(draft).empty());
	// A preset to select that is gone selects the first.
	CHECK(DraftOf({ Named("A") }, 5).selected == 0u);
}

// A drag hands the old place of each row in its new order.
void ADragMovesTheSelectionAndTheChoiceWithTheirRows() {
	PresetDraft draft = ThreeRows();
	draft.selected = 0;
	ChooseRow(draft, "list", 2, std::string("A"));
	ReorderDraftRows(draft, { 2, 0, 1 });
	CHECK(Names(draft) == std::vector<std::string>({ "C", "A", "B" }));
	CHECK(draft.selected == 1u);
	CHECK(ChosenRow(draft, "list") == 0u);
}

void AnOrderThatIsNoPermutationChangesNothing() {
	PresetDraft draft = ThreeRows();
	ReorderDraftRows(draft, { 0, 0, 1 });
	ReorderDraftRows(draft, { 0, 1 });
	ReorderDraftRows(draft, { 0, 1, 3 });
	CHECK(Names(draft) == std::vector<std::string>({ "A", "B", "C" }));
}

// Alt+Up and Alt+Down move the row one place, and do nothing at the end it is moving to.
void TheKeysMoveARowOnePlace() {
	PresetDraft draft = ThreeRows();
	draft.selected = 1;
	ReorderDraftRows(draft, *OrderMovingRow(3, 1, 1));
	CHECK(Names(draft) == std::vector<std::string>({ "A", "C", "B" }));
	CHECK(draft.selected == 2u);
	ReorderDraftRows(draft, *OrderMovingRow(3, 2, -1));
	CHECK(Names(draft) == std::vector<std::string>({ "A", "B", "C" }));
	CHECK(draft.selected == 1u);
	CHECK(!OrderMovingRow(3, 0, -1));
	CHECK(!OrderMovingRow(3, 2, 1));
	CHECK(!OrderMovingRow(3, 3, -1));
}

void ARemovedRowTakesItsChoiceWithIt() {
	PresetDraft draft = ThreeRows();
	ChooseRow(draft, "list", 1, std::nullopt);
	RemoveDraftRow(draft, 1);
	CHECK(Names(draft) == std::vector<std::string>({ "A", "C" }));
	CHECK(!ChosenRow(draft, "list"));
	CHECK(draft.selected == 1u);

	PresetDraft other = ThreeRows();
	ChooseRow(other, "list", 2, std::nullopt);
	RemoveDraftRow(other, 0);
	CHECK(ChosenRow(other, "list") == 1u);
	// The last row went: the new last row is selected.
	RemoveDraftRow(other, 1);
	CHECK(other.selected == 0u);
}

void AnInsertedRowIsSelectedAndNew() {
	PresetDraft draft = ThreeRows();
	ChooseRow(draft, "list", 1, std::nullopt);
	InsertDraftRow(draft, 1, Named("New"));
	CHECK(Names(draft) == std::vector<std::string>({ "A", "New", "B", "C" }));
	CHECK(draft.selected == 1u);
	CHECK(ChosenRow(draft, "list") == 2u);
	CHECK(draft.rows[1].savedName.empty());
	// A new preset is no rename.
	CHECK(DraftRenames(draft).empty());
}

// The row a playlist uses is found by the name the preset was saved under, so it stays on a preset being renamed.
void TheRowInUseFollowsTheSavedName() {
	PresetDraft draft = ThreeRows();
	draft.rows[1].preset.name = "Renamed";
	CHECK(RowSavedAs(draft, std::string("b")) == 1u);
	using Renames = std::vector<std::pair<std::string, std::string>>;
	CHECK(DraftRenames(draft) == Renames({ { "B", "Renamed" } }));
	CHECK(!RowSavedAs(draft, std::nullopt));
	CHECK(!RowSavedAs(draft, std::string("Gone")));
}

// "Use for this playlist" keeps the row for the playlist it was pressed for, until Apply.
void TheChoiceIsKeptForItsPlaylist() {
	PresetDraft draft = ThreeRows();
	ChooseRow(draft, "first", 2, std::string("A"));
	CHECK(ChosenRow(draft, "first") == 2u);
	CHECK(!ChosenRow(draft, "second"));
	// None in use: any row is a choice.
	ChooseRow(draft, "second", 0, std::nullopt);
	CHECK(ChosenRow(draft, "second") == 0u);
}

// Choosing for a second playlist, even the row it uses already, leaves the first playlist's choice.
void EveryPlaylistKeepsItsOwnChoice() {
	PresetDraft draft = ThreeRows();
	ChooseRow(draft, "first", 2, std::string("A"));
	ChooseRow(draft, "second", 1, std::string("A"));
	ChooseRow(draft, "second", 1, std::string("B"));
	CHECK(ChosenRow(draft, "first") == 2u);
	CHECK(!ChosenRow(draft, "second"));
	ChooseRow(draft, "first", 1, std::string("A"));
	CHECK(ChosenRow(draft, "first") == 1u);
	CHECK(draft.choices.size() == 1u);
}

// With the choice gone, nothing is left to apply.
void ChoosingTheRowInUseDropsTheChoice() {
	PresetDraft draft = ThreeRows();
	ChooseRow(draft, "list", 2, std::string("A"));
	ChooseRow(draft, "list", 0, std::string("A"));
	CHECK(draft.choices.empty());
	CHECK(!ChosenRow(draft, "list"));
}

// A choice is compared with what the playlist shows without it after Apply, not with what was on screen: a preset of its
// own, else the default chosen on the page, else the saved default.
void AChoiceIsComparedWithWhatAppliesWithoutIt() {
	const std::optional<std::string> none, savedDefault = "A";
	// "Set as default" on B, not applied yet: the saved default A is a choice for the playlist now, and B is not.
	PresetDraft draft = ThreeRows();
	ChooseRow(draft, kDefaultChoice, 1, none, savedDefault);
	ChooseRow(draft, "list", 0, none, savedDefault);
	CHECK(ChosenRow(draft, "list") == 0u);
	ChooseRow(draft, "list", 1, none, savedDefault);
	CHECK(!ChosenRow(draft, "list"));
	CHECK(ChosenRow(draft, kDefaultChoice) == 1u);
	// A preset of its own wins over both.
	ChooseRow(draft, "own", 1, std::string("C"), savedDefault);
	CHECK(ChosenRow(draft, "own") == 1u);
	ChooseRow(draft, "own", 2, std::string("C"), savedDefault);
	CHECK(!ChosenRow(draft, "own"));
	// None of its own: every row is a choice, the default too.
	ChooseRow(draft, "none", 1, std::string(kUngroupedPresetMark), savedDefault);
	CHECK(ChosenRow(draft, "none") == 1u);
	// Its own preset gone, saved or on the page only: the default counts.
	ChooseRow(draft, "gone", 1, std::string("Gone"), savedDefault);
	CHECK(!ChosenRow(draft, "gone"));
	RemoveDraftRow(draft, 2);
	ChooseRow(draft, "own", 1, std::string("C"), savedDefault);
	CHECK(!ChosenRow(draft, "own"));
	// The default is compared with the one saved, not with its own choice.
	ChooseRow(draft, kDefaultChoice, 1, none, savedDefault);
	CHECK(ChosenRow(draft, kDefaultChoice) == 1u);
	ChooseRow(draft, kDefaultChoice, 0, none, savedDefault);
	CHECK(!ChosenRow(draft, kDefaultChoice));
}

void SavingConfirmsNamesAndDropsTheChoice() {
	PresetDraft draft = ThreeRows();
	draft.rows[0].preset.name = "Z";
	InsertDraftRow(draft, 3, Named("New"));
	ChooseRow(draft, "list", 3, std::nullopt);
	MarkDraftSaved(draft);
	CHECK(DraftRenames(draft).empty());
	CHECK(draft.rows[3].savedName == "New");
	CHECK(draft.choices.empty());
}

// "Set as default" shows on a playlist that shows the default, unless the playlist has a choice of its own. A playlist
// with a preset of its own does not show it.
void TheDefaultChosenShowsWhereTheDefaultIs() {
	PresetDraft draft = ThreeRows();
	ChooseRow(draft, kDefaultChoice, 1, std::nullopt, std::string("A"));
	ChooseRow(draft, "own", 2, std::string("A"));
	const std::vector<ChoicePreview> previews = ChoicePreviews(draft);
	const auto shownName = [&](const std::string& playlist, bool followsDefault) -> std::string {
		const std::optional<PresetPreview> shown = PreviewFor(previews, playlist, followsDefault);
		return shown ? shown->preset.name : "";
	};
	CHECK(shownName("other", true) == "B");
	CHECK(shownName("other", false).empty());
	CHECK(shownName("own", true) == "C");
	CHECK(shownName("own", false) == "C");
	// Choosing the default's own row takes the choice back.
	ChooseRow(draft, kDefaultChoice, 0, std::nullopt, std::string("A"));
	CHECK(!ChosenRow(draft, kDefaultChoice));
}


std::vector<std::string> Names(const std::vector<GroupPreset>& presets) {
	std::vector<std::string> names;
	for (const GroupPreset& preset : presets) names.push_back(preset.name);
	return names;
}

// A new name is a rename.
void TheEditorSavesAPresetInItsPlace() {
	const std::vector<GroupPreset> saved = { Named("A"), Named("B"), Named("C") };
	GroupPreset edited = Named("Renamed");
	edited.coverDisplay = CoverDisplay::Text;
	const SavedEdit edit = SaveEdit(saved, "B", edited, "");
	CHECK(Names(edit.presets) == std::vector<std::string>({ "A", "Renamed", "C" }));
	CHECK(edit.presets[1].coverDisplay == CoverDisplay::Text);
	using Renames = std::vector<std::pair<std::string, std::string>>;
	CHECK(edit.renames == Renames({ { "B", "Renamed" } }));
	CHECK(SaveEdit(saved, "B", Named("B"), "").renames.empty());
}

// A new preset goes after the one it was added below, or last when that one is not saved.
void TheEditorSavesANewPresetBelowTheSelectedOne() {
	const std::vector<GroupPreset> saved = { Named("A"), Named("B"), Named("C") };
	CHECK(Names(SaveEdit(saved, "", Named("New"), "A").presets) == std::vector<std::string>({ "A", "New", "B", "C" }));
	CHECK(Names(SaveEdit(saved, "", Named("New"), "").presets) == std::vector<std::string>({ "A", "B", "C", "New" }));
	CHECK(Names(SaveEdit(saved, "", Named("New"), "Gone").presets) == std::vector<std::string>({ "A", "B", "C", "New" }));
	// A row saved under a name that is gone (after Reset page) is saved as new.
	CHECK(Names(SaveEdit(saved, "Gone", Named("Gone"), "C").presets) == std::vector<std::string>({ "A", "B", "C", "Gone" }));
	CHECK(SaveEdit(saved, "", Named("New"), "A").renames.empty());
}

// The order the page has not applied stays.
void TheRowTakesTheSavedEdit() {
	PresetDraft draft = ThreeRows();
	ReorderDraftRows(draft, { 2, 0, 1 });
	TakeSavedEdit(draft, 1, Named("Renamed"));
	CHECK(Names(draft) == std::vector<std::string>({ "C", "Renamed", "B" }));
	CHECK(draft.rows[1].savedName == "Renamed");
	CHECK(DraftRenames(draft).empty());

	InsertSavedRow(draft, 2, Named("New"));
	CHECK(Names(draft) == std::vector<std::string>({ "C", "Renamed", "New", "B" }));
	CHECK(draft.selected == 2u);
	CHECK(draft.rows[2].savedName == "New");
}

// A name of another saved preset or row is taken, the row's own name and the name it was saved under are not.
void TheEditorChecksTheName() {
	const std::vector<GroupPreset> saved = { Named("A"), Named("B"), Named("C") };
	PresetDraft draft = DraftOf(saved, 0);
	CHECK(CheckEditedName(saved, draft, 1, "B") == PresetNameProblem::None);
	CHECK(CheckEditedName(saved, draft, 1, "b") == PresetNameProblem::None);
	CHECK(CheckEditedName(saved, draft, 1, "New") == PresetNameProblem::None);
	CHECK(CheckEditedName(saved, draft, 1, "a") == PresetNameProblem::Duplicate);
	CHECK(CheckEditedName(saved, draft, std::nullopt, "B") == PresetNameProblem::Duplicate);
	CHECK(CheckEditedName(saved, draft, 1, "  ") == PresetNameProblem::Empty);
	CHECK(CheckEditedName(saved, draft, 1, "") == PresetNameProblem::Empty);
	// A row removed on the page is still saved until Apply, so its name is still taken.
	RemoveDraftRow(draft, 2);
	CHECK(CheckEditedName(saved, draft, std::nullopt, "C") == PresetNameProblem::Duplicate);
}

// After Reset the page waits for Apply as a whole: the editor changes the page's rows only, so a Cancel on the page
// leaves no edited default among the saved presets. Apply ends the wait.
void AfterResetTheEditorChangesOnlyThePage() {
	PresetDraft draft = ThreeRows();
	CHECK(EditorSavesAtOnce(draft));
	draft = ResetDraft({ Named("Default"), Named("Other") });
	CHECK(!EditorSavesAtOnce(draft));
	TakeDraftEdit(draft, 0, Named("Edited"));
	CHECK(draft.rows[0].preset.name == "Edited");
	CHECK(draft.rows[0].savedName == "Default");
	InsertDraftRow(draft, 1, Named("Added"));
	CHECK(Names(draft) == std::vector<std::string>({ "Edited", "Added", "Other" }));
	CHECK(draft.rows[1].savedName.empty());
	// A saved name the reset list does not hold is free: Apply saves the rows in place of every saved preset.
	const std::vector<GroupPreset> saved = { Named("Mine"), Named("Default") };
	CHECK(CheckEditedName(saved, draft, 0, "Mine") == PresetNameProblem::None);
	CHECK(CheckEditedName(saved, draft, 0, "other") == PresetNameProblem::Duplicate);
	MarkDraftSaved(draft);
	CHECK(EditorSavesAtOnce(draft));
	CHECK(CheckEditedName(saved, draft, 0, "Mine") == PresetNameProblem::Duplicate);
}

// A panel shows the choice for its playlist with the row as the page holds it now; another playlist shows its own.
void APanelShowsTheChoiceForItsPlaylist() {
	PresetDraft draft = ThreeRows();
	ChooseRow(draft, "first", 2, std::string("A"));
	const std::optional<PresetPreview> shown = PreviewFor(ChoicePreviews(draft), "first", true);
	CHECK(shown && shown->preset.name == "C" && shown->savedName == "C");
	CHECK(!PreviewFor(ChoicePreviews(draft), "second", true));
	// Several presses for the same playlist: the last one shows.
	ChooseRow(draft, "first", 1, std::string("A"));
	CHECK(PreviewFor(ChoicePreviews(draft), "first", true)->preset.name == "B");
	// Choosing the row the playlist uses ends the preview.
	ChooseRow(draft, "first", 0, std::string("A"));
	CHECK(!PreviewFor(ChoicePreviews(draft), "first", true));
}

// The preview follows the row: an edit and a rename show, a reorder keeps it, a removed row ends it, Apply ends it.
void ThePreviewFollowsItsRow() {
	PresetDraft draft = ThreeRows();
	ChooseRow(draft, "first", 2, std::string("A"));
	GroupPreset edited = Named("C2");
	edited.sortPattern = "%date%";
	TakeSavedEdit(draft, 2, edited);
	std::optional<PresetPreview> shown = PreviewFor(ChoicePreviews(draft), "first", true);
	CHECK(shown->preset.name == "C2" && shown->savedName == "C2" && shown->preset.sortPattern == "%date%");
	ReorderDraftRows(draft, { 2, 0, 1 });
	CHECK(PreviewFor(ChoicePreviews(draft), "first", true)->preset.name == "C2");
	RemoveDraftRow(draft, 0);
	CHECK(!PreviewFor(ChoicePreviews(draft), "first", true));
	ChooseRow(draft, "first", 1, std::string("A"));
	MarkDraftSaved(draft);
	CHECK(ChoicePreviews(draft).empty());
}

// A panel looks the same with a preset of another name; the saved name counts, as info lines are kept under it.
void PreviewsLookTheSameWithoutTheName() {
	const PresetPreview album{ Named("Album"), "Album" };
	PresetPreview renamed = album;
	renamed.preset.name = "Albums";
	CHECK(LooksSame(album, renamed));
	renamed.savedName = "Albums";
	CHECK(!LooksSame(album, renamed));
	PresetPreview other = album;
	other.preset.coverPattern = "%artist%";
	CHECK(!LooksSame(album, other));
	CHECK(!LooksSame(album, std::nullopt));
	CHECK(LooksSame(std::nullopt, std::nullopt));
}

void NamesAreSavedWithoutSpacesAtTheEnds() {
	CHECK(TrimmedPresetName("Album ") == "Album");
	CHECK(TrimmedPresetName(" \tAlbum  Disc\t ") == "Album  Disc");
	CHECK(TrimmedPresetName("Album") == "Album");
	CHECK(TrimmedPresetName("   ").empty());
	CHECK(TrimmedPresetName("").empty());
}

// A pasted tab or line break is a space from the start, as it is once saved: playlists find their preset by its name.
void ANameIsReadAsItIsSaved() {
	GroupPreset preset;
	preset.name = TrimmedPresetName("Album\tby\r\nyear\n");
	CHECK(preset.name == "Album by  year");
	const std::vector<GroupPreset> saved = ParsePresets(SerializePresets({ preset }));
	CHECK(saved.size() == 1 && saved[0].name == preset.name);
	CHECK(TrimmedPresetName("\r\n").empty());
}

} // namespace

void RunPresetDraftTests() {
	ADraftStartsAsSaved();
	ADragMovesTheSelectionAndTheChoiceWithTheirRows();
	AnOrderThatIsNoPermutationChangesNothing();
	TheKeysMoveARowOnePlace();
	ARemovedRowTakesItsChoiceWithIt();
	AnInsertedRowIsSelectedAndNew();
	TheRowInUseFollowsTheSavedName();
	TheChoiceIsKeptForItsPlaylist();
	EveryPlaylistKeepsItsOwnChoice();
	ChoosingTheRowInUseDropsTheChoice();
	AChoiceIsComparedWithWhatAppliesWithoutIt();
	SavingConfirmsNamesAndDropsTheChoice();
	TheDefaultChosenShowsWhereTheDefaultIs();
	TheEditorSavesAPresetInItsPlace();
	TheEditorSavesANewPresetBelowTheSelectedOne();
	TheRowTakesTheSavedEdit();
	TheEditorChecksTheName();
	AfterResetTheEditorChangesOnlyThePage();
	APanelShowsTheChoiceForItsPlaylist();
	ThePreviewFollowsItsRow();
	PreviewsLookTheSameWithoutTheName();
	NamesAreSavedWithoutSpacesAtTheEnds();
	ANameIsReadAsItIsSaved();
}
