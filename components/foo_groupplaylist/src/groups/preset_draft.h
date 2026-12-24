#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "common/tab_lines.h"
#include "groups/group_preset.h"

// Standard library only, so the unit tests build without the foobar2000 SDK.

// The Groups page's list, kept until Apply: the order, removed presets and the presets chosen for playlists. The preset
// editor saves its preset at once, into the saved presets and the draft both.
struct PresetDraft {
	struct Row {
		GroupPreset preset;
		std::string savedName;
	};
	std::vector<Row> rows;
	std::optional<size_t> selected;
	// The rows picked with "Use for this playlist", one per playlist, until Apply. playlist is the caller's key for a
	// playlist. The empty key (kDefaultChoice) holds the row picked with "Set as default", for every playlist that has no
	// preset of its own.
	struct Choice {
		std::string playlist;
		size_t row;
	};
	std::vector<Choice> choices;
	// Reset put the default presets in the list, to be saved by Apply like the rest of the page (ResetDraft).
	bool reset = false;
};

// The key of the choice of a default (PresetDraft::choices).
inline const std::string kDefaultChoice;

inline PresetDraft DraftOf(const std::vector<GroupPreset>& saved, size_t select) {
	PresetDraft draft;
	for (const GroupPreset& preset : saved) draft.rows.push_back({ preset, preset.name });
	if (!draft.rows.empty()) draft.selected = select < draft.rows.size() ? select : 0;
	return draft;
}

inline std::vector<GroupPreset> DraftPresets(const PresetDraft& draft) {
	std::vector<GroupPreset> presets;
	for (const PresetDraft::Row& row : draft.rows) presets.push_back(row.preset);
	return presets;
}

// Old and new name of every saved preset that was renamed, so panels and playlists keep using it.
inline std::vector<std::pair<std::string, std::string>> DraftRenames(const PresetDraft& draft) {
	std::vector<std::pair<std::string, std::string>> renames;
	for (const PresetDraft::Row& row : draft.rows) {
		if (!row.savedName.empty() && row.savedName != row.preset.name) renames.push_back({ row.savedName, row.preset.name });
	}
	return renames;
}

// Call after Apply saved the rows and carried out the choices.
inline void MarkDraftSaved(PresetDraft& draft) {
	for (PresetDraft::Row& row : draft.rows) row.savedName = row.preset.name;
	draft.choices.clear();
	draft.reset = false;
}

// The page's Reset: the default presets, waiting for Apply. Until then nothing the page shows is saved, so the editor
// does not save either (EditorSavesAtOnce), and Cancel on the page leaves the saved presets as they were.
inline PresetDraft ResetDraft(const std::vector<GroupPreset>& defaults) {
	PresetDraft draft = DraftOf(defaults, 0);
	draft.reset = true;
	return draft;
}

// Whether the editor's OK saves the preset at once, as it does unless the page holds a Reset not applied yet. Then the
// edit goes in the page's list only (TakeDraftEdit, InsertDraftRow).
inline bool EditorSavesAtOnce(const PresetDraft& draft) {
	return !draft.reset;
}

// The editor changed a row the page has not saved: the row holds the edit, saved with the page.
inline void TakeDraftEdit(PresetDraft& draft, size_t row, GroupPreset edited) {
	if (row >= draft.rows.size()) return;
	draft.rows[row].preset = std::move(edited);
}

inline std::optional<size_t> ChosenRow(const PresetDraft& draft, const std::string& playlist) {
	for (const PresetDraft::Choice& choice : draft.choices) {
		if (choice.playlist == playlist) return choice.row;
	}
	return std::nullopt;
}

// Drops the playlist's choice, so the playlist keeps the preset it uses.
inline void DropChoice(PresetDraft& draft, const std::string& playlist) {
	draft.choices.erase(std::remove_if(draft.choices.begin(), draft.choices.end(),
		[&](const PresetDraft::Choice& choice) { return choice.playlist == playlist; }), draft.choices.end());
}

// The new row is selected.
inline void InsertDraftRow(PresetDraft& draft, size_t at, GroupPreset preset) {
	if (at > draft.rows.size()) at = draft.rows.size();
	draft.rows.insert(draft.rows.begin() + static_cast<std::ptrdiff_t>(at), { std::move(preset), "" });
	for (PresetDraft::Choice& choice : draft.choices) {
		if (choice.row >= at) ++choice.row;
	}
	draft.selected = at;
}

// The row that takes the removed one's place is selected, or the last row when the last one went.
inline void RemoveDraftRow(PresetDraft& draft, size_t at) {
	if (at >= draft.rows.size()) return;
	draft.rows.erase(draft.rows.begin() + static_cast<std::ptrdiff_t>(at));
	draft.choices.erase(std::remove_if(draft.choices.begin(), draft.choices.end(),
		[&](const PresetDraft::Choice& choice) { return choice.row == at; }), draft.choices.end());
	for (PresetDraft::Choice& choice : draft.choices) {
		if (choice.row > at) --choice.row;
	}
	if (draft.rows.empty()) draft.selected.reset();
	else draft.selected = at < draft.rows.size() ? at : draft.rows.size() - 1;
}

// order[i] is the old place of the row that goes to place i, as libPPUI's list control hands a drag. The selection and
// the choice for the playlist move with their rows. An order that is not a permutation of the rows changes nothing.
inline void ReorderDraftRows(PresetDraft& draft, const std::vector<size_t>& order) {
	const size_t count = draft.rows.size();
	if (order.size() != count) return;
	std::vector<bool> seen(count, false);
	for (const size_t old : order) {
		if (old >= count || seen[old]) return;
		seen[old] = true;
	}
	std::vector<PresetDraft::Row> rows;
	for (const size_t old : order) rows.push_back(std::move(draft.rows[old]));
	draft.rows = std::move(rows);
	const auto newPlace = [&](size_t old) {
		for (size_t index = 0; index < count; ++index) {
			if (order[index] == old) return index;
		}
		return old;
	};
	if (draft.selected) draft.selected = newPlace(*draft.selected);
	for (PresetDraft::Choice& choice : draft.choices) choice.row = newPlace(choice.row);
}

// The order that moves the row at from by step places (-1 up, 1 down), or nothing when it is already at that end.
inline std::optional<std::vector<size_t>> OrderMovingRow(size_t count, size_t from, int step) {
	const long long target = static_cast<long long>(from) + step;
	if (from >= count || target < 0 || target >= static_cast<long long>(count) || step == 0) return std::nullopt;
	std::vector<size_t> order;
	for (size_t index = 0; index < count; ++index) order.push_back(index);
	const size_t to = static_cast<size_t>(target);
	const size_t moved = order[from];
	order.erase(order.begin() + static_cast<std::ptrdiff_t>(from));
	order.insert(order.begin() + static_cast<std::ptrdiff_t>(to), moved);
	return order;
}

// The row saved under inUse, the name of a preset in use, as a panel finds a preset by name. None for "None" or a preset
// not saved.
inline std::optional<size_t> RowSavedAs(const PresetDraft& draft, const std::optional<std::string>& inUse) {
	if (!inUse || inUse->empty()) return std::nullopt;
	std::vector<GroupPreset> saved(draft.rows.size());
	for (size_t index = 0; index < draft.rows.size(); ++index) saved[index].name = draft.rows[index].savedName;
	return FindPresetByName(saved, *inUse);
}

// The row the playlist would show after Apply without a choice of its own: the preset saved for it (own, or
// kUngroupedPresetMark for "None"), or without one, or when it is gone from the page, the default, which is the one
// chosen on the page before the one saved (savedDefault). None for "None" and when the panels differ. Without its choice
// the default is the one saved.
inline std::optional<size_t> RowWithoutChoice(const PresetDraft& draft, const std::string& playlist, const std::optional<std::string>& own,
                                              const std::optional<std::string>& savedDefault) {
	if (playlist != kDefaultChoice) {
		if (own == kUngroupedPresetMark) return std::nullopt;
		if (const std::optional<size_t> row = RowSavedAs(draft, own)) return row;
		if (const std::optional<size_t> chosen = ChosenRow(draft, kDefaultChoice)) return chosen;
	}
	return RowSavedAs(draft, savedDefault);
}

// A row picked with "Use for this playlist", or "Set as default" (kDefaultChoice). Choosing the row the playlist shows
// without a choice drops its choice instead. own and savedDefault as for RowWithoutChoice.
inline void ChooseRow(PresetDraft& draft, const std::string& playlist, size_t row, const std::optional<std::string>& own,
                      const std::optional<std::string>& savedDefault = std::nullopt) {
	DropChoice(draft, playlist);
	if (row >= draft.rows.size() || RowWithoutChoice(draft, playlist, own, savedDefault) == row) return;
	draft.choices.push_back({ playlist, row });
}

// A row picked with "Use for this playlist", as the panels show it before Apply. savedName is the name the row was
// saved under, by which a panel finds it among the saved presets; empty for a row not saved yet.
struct PresetPreview {
	GroupPreset preset;
	std::string savedName;
};

// A playlist's choice with the preset of its row. playlist is the key of PresetDraft::Choice.
struct ChoicePreview {
	std::string playlist;
	PresetPreview shown;
};

// What the panels show of the page's choices: every choice with its row as the page holds it now, so an edit, a rename
// or a Reset of the row shows too, and a removed row has no choice left (RemoveDraftRow).
inline std::vector<ChoicePreview> ChoicePreviews(const PresetDraft& draft) {
	std::vector<ChoicePreview> previews;
	for (const PresetDraft::Choice& choice : draft.choices) {
		if (choice.row < draft.rows.size()) previews.push_back({ choice.playlist, { draft.rows[choice.row].preset, draft.rows[choice.row].savedName } });
	}
	return previews;
}

// The preview a panel shows for the playlist with this key: the choice for it, or else, when the playlist shows the
// default (followsDefault), the default chosen. None when the panel shows its own preset.
inline std::optional<PresetPreview> PreviewFor(const std::vector<ChoicePreview>& previews, const std::string& playlist, bool followsDefault) {
	const ChoicePreview* asDefault = nullptr;
	for (const ChoicePreview& preview : previews) {
		if (preview.playlist == kDefaultChoice) {
			if (followsDefault) asDefault = &preview;
		} else if (preview.playlist == playlist) {
			return preview.shown;
		}
	}
	return asDefault ? std::optional<PresetPreview>(asDefault->shown) : std::nullopt;
}

// Whether two previews look the same in a panel, which does not show the preset's name.
inline bool LooksSame(const std::optional<PresetPreview>& a, const std::optional<PresetPreview>& b) {
	if (a.has_value() != b.has_value()) return false;
	if (!a) return true;
	GroupPreset left = a->preset;
	GroupPreset right = b->preset;
	left.name = right.name;
	return a->savedName == b->savedName && left == right;
}

// The name as the editor saves it (FieldText): without spaces at either end, which would make two names that look the
// same.
inline std::string TrimmedPresetName(const std::string& typed) {
	const std::string name = FieldText(typed);
	const size_t first = name.find_first_not_of(' ');
	if (first == std::string::npos) return {};
	return name.substr(first, name.find_last_not_of(' ') - first + 1);
}

inline bool IsEmptyPresetName(const std::string& name) {
	return name.find_first_not_of(' ') == std::string::npos || name == kUngroupedPresetMark;
}

// Whether the editor may save its preset under name. The names of the saved presets and of the page's rows are taken,
// but for the row being edited (row; none for a new preset) and the name that row was saved under. After Reset the
// editor saves into the page's rows only, which Apply saves in place of every saved preset, so only the rows count.
inline PresetNameProblem CheckEditedName(const std::vector<GroupPreset>& saved, const PresetDraft& draft, std::optional<size_t> row,
                                         const std::string& name) {
	if (IsEmptyPresetName(name)) return PresetNameProblem::Empty;
	const std::string ownSavedName = row && *row < draft.rows.size() ? draft.rows[*row].savedName : std::string();
	for (const GroupPreset& preset : draft.reset ? std::vector<GroupPreset>() : saved) {
		if (SamePresetName(preset.name, name) && (ownSavedName.empty() || !SamePresetName(preset.name, ownSavedName))) return PresetNameProblem::Duplicate;
	}
	for (size_t index = 0; index < draft.rows.size(); ++index) {
		if (index != row && SamePresetName(draft.rows[index].preset.name, name)) return PresetNameProblem::Duplicate;
	}
	return PresetNameProblem::None;
}

// What the editor saves: every saved preset, and the rename when the edit renamed one.
struct SavedEdit {
	std::vector<GroupPreset> presets;
	std::vector<std::pair<std::string, std::string>> renames;
};

// The saved presets with the edited one in them. The preset saved under savedName takes the edit in its place. A preset
// not saved yet goes after the one saved under after, or last.
inline SavedEdit SaveEdit(std::vector<GroupPreset> saved, const std::string& savedName, GroupPreset edited, const std::string& after) {
	SavedEdit result;
	const std::optional<size_t> own = savedName.empty() ? std::nullopt : FindPresetByExactName(saved, savedName);
	if (own) {
		if (saved[*own].name != edited.name) result.renames.push_back({ saved[*own].name, edited.name });
		saved[*own] = std::move(edited);
	} else {
		const std::optional<size_t> before = after.empty() ? std::nullopt : FindPresetByExactName(saved, after);
		saved.insert(before ? saved.begin() + static_cast<std::ptrdiff_t>(*before + 1) : saved.end(), std::move(edited));
	}
	result.presets = std::move(saved);
	return result;
}

// The editor saved the row: it holds the edited preset, saved under its name now.
inline void TakeSavedEdit(PresetDraft& draft, size_t row, GroupPreset edited) {
	if (row >= draft.rows.size()) return;
	draft.rows[row].savedName = edited.name;
	draft.rows[row].preset = std::move(edited);
}

// A preset the editor added and saved goes in at at, selected.
inline void InsertSavedRow(PresetDraft& draft, size_t at, GroupPreset preset) {
	const std::string name = preset.name;
	InsertDraftRow(draft, at, std::move(preset));
	draft.rows[*draft.selected].savedName = name;
}
