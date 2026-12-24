#include "check.h"

#include <optional>
#include <string>
#include <vector>

#include "groups/preset_users.h"

namespace {

using Names = std::vector<std::string>;

const Names kRows = { "Album", "OST", "Artist" };

PlaylistGrouping Picked(const std::string& name, const std::string& preset) {
	return { name, preset };
}

PlaylistGrouping NotPicked(const std::string& name) {
	return { name, std::nullopt };
}

std::string TextOf(const PresetUsers& users) {
	return PresetUsersText(users, "Default").text;
}

// The bold part of a row's text.
std::string BoldOf(const PresetUsers& users) {
	const PresetUsersLine line = PresetUsersText(users, "Default");
	return line.text.substr(line.boldFrom, line.boldTo - line.boldFrom);
}

// The names are in playlist order. The default's row names no playlist that only shows it as the default.
void PickedPlaylistsAreNamedAndTheDefaultIsSaid() {
	const std::vector<PresetUsers> users = PresetUsersOf(kRows,
		{ Picked("Jazz", "OST"), NotPicked("Rock"), Picked("Games", "OST"), NotPicked("New") }, std::nullopt, std::string("Album"), true);
	CHECK(users[0].names.empty() && users[0].isDefault);
	CHECK(users[1].names == Names({ "Jazz", "Games" }) && !users[1].isDefault);
	CHECK(users[2].names.empty() && !users[2].isDefault);
	CHECK(TextOf(users[0]) == "Default");
	CHECK(TextOf(users[1]) == "Jazz, Games");
	CHECK(TextOf(users[2]).empty());
}

// The default is said even when every playlist picked another preset, and a playlist that picked the default's preset
// itself comes after it.
void TheDefaultIsSaidBeforeTheNames() {
	const std::vector<PresetUsers> users = PresetUsersOf(kRows, { Picked("Jazz", "Album"), Picked("Games", "OST") }, std::nullopt,
		std::string("Album"), true);
	CHECK(TextOf(users[0]) == "Default, Jazz");
	CHECK(BoldOf(users[0]).empty());
}

// What the active playlist shows is bold: its own name first in its row, or the default's word when it shows the default.
void WhatTheActivePlaylistShowsIsBold() {
	const std::vector<PresetUsers> picked = PresetUsersOf(kRows, { Picked("Jazz", "OST"), Picked("Games", "OST") }, 1, std::string("OST"), true);
	CHECK(picked[1].names == Names({ "Games", "Jazz" }));
	CHECK(picked[1].activeFirst && !picked[1].activeFollows);
	CHECK(TextOf(picked[1]) == "Default, Games, Jazz");
	CHECK(BoldOf(picked[1]) == "Games");

	const std::vector<PresetUsers> follows = PresetUsersOf(kRows, { Picked("Jazz", "Album"), NotPicked("Rock"), NotPicked("New") }, 1,
		std::string("Album"), true);
	CHECK(follows[0].names == Names({ "Jazz" }));
	CHECK(follows[0].activeFollows && !follows[0].activeFirst);
	CHECK(TextOf(follows[0]) == "Default, Jazz");
	CHECK(BoldOf(follows[0]) == "Default");
	CHECK(!follows[1].activeFirst && !follows[1].activeFollows);
}

// A playlist showing None of its own is in no row, and when the default is None, the playlists that show it are in none
// either.
void NoneIsInNoRow() {
	const std::vector<PresetUsers> users = PresetUsersOf(kRows, { Picked("Plain", kUngroupedPresetMark), NotPicked("Rock") }, 0,
		std::nullopt, true);
	for (const PresetUsers& entry : users) CHECK(entry.names.empty() && !entry.isDefault && !entry.activeFirst && !entry.activeFollows);
}

// The panels find a preset by its saved name, in any case and by an old spelling. A preset picked but gone leaves the
// playlist with the default.
void PresetsAreFoundAsThePanelsFindThem() {
	const std::vector<PresetUsers> users = PresetUsersOf(kRows, { Picked("Jazz", "ost"), Picked("Gone", "Removed") }, 1,
		std::string("Album"), true);
	CHECK(users[1].names == Names({ "Jazz" }));
	CHECK(users[0].names.empty() && users[0].isDefault && users[0].activeFollows);
}

// A row not saved yet is used by no playlist, even one that picked a preset of the same name.
void ARowNotSavedHasNoPlaylists() {
	const std::vector<PresetUsers> users = PresetUsersOf({ "Album", "" }, { Picked("Jazz", "") }, std::nullopt, std::string("Album"), true);
	CHECK(users[1].names.empty() && !users[1].isDefault);
	CHECK(users[0].isDefault);
}

// With one preset for every playlist, picks are not read: every playlist shows the default.
void OnePresetForAllIgnoresThePicks() {
	const std::vector<PresetUsers> users = PresetUsersOf(kRows, { Picked("Jazz", "OST"), NotPicked("Rock") }, 1, std::string("Artist"), false);
	CHECK(users[1].names.empty());
	CHECK(users[2].names.empty() && users[2].isDefault && users[2].activeFollows);
}

// Panels whose defaults differ, or no panel: no row is the default.
void NoDefaultLeavesTheRestOut() {
	const std::vector<PresetUsers> users = PresetUsersOf(kRows, { Picked("Jazz", "OST"), NotPicked("Rock") }, 1, std::nullopt, true);
	CHECK(users[1].names == Names({ "Jazz" }));
	for (const PresetUsers& entry : users) CHECK(!entry.isDefault && !entry.activeFollows);
}

// A row chosen on the page and not applied yet wins over the pick, and a default chosen wins over the panels' default.
void ChosenRowsWinUntilApply() {
	PlaylistGrouping jazz = Picked("Jazz", "OST");
	jazz.chosenRow = 2;
	const std::vector<PresetUsers> users = PresetUsersOf(kRows, { jazz, NotPicked("Rock") }, 0, std::string("Album"), true);
	CHECK(users[1].names.empty());
	CHECK(users[2].names == Names({ "Jazz" }) && users[2].activeFirst);

	const std::vector<PresetUsers> chosenDefault = PresetUsersOf(kRows, { NotPicked("Rock"), Picked("Jazz", "OST") }, 0, std::string("Album"),
		true, 1);
	CHECK(!chosenDefault[0].isDefault);
	CHECK(chosenDefault[1].isDefault && chosenDefault[1].activeFollows);
	CHECK(TextOf(chosenDefault[1]) == "Default, Jazz");

	// A row that is gone counts as no choice.
	PlaylistGrouping gone = Picked("Jazz", "OST");
	gone.chosenRow = 9;
	CHECK(PresetUsersOf(kRows, { gone }, std::nullopt, std::nullopt, true, 9)[1].names == Names({ "Jazz" }));
}

// Three names at most, then how many more. The bold part counts bytes, so a name in Korean is bold whole.
void ManyNamesAreShortened() {
	PresetUsers users;
	users.names = { "OST", "Jazz", "Classical", "Rock", "Games" };
	CHECK(TextOf(users) == "OST, Jazz, Classical +2");
	users.isDefault = true;
	CHECK(TextOf(users) == "Default, OST, Jazz, Classical +2");
	CHECK(ShortList({ "A", "B", "C" }, 3) == "A, B, C");
	CHECK(ShortList({}, 3).empty());

	PresetUsers korean;
	korean.names = { "재즈", "OST" };
	korean.activeFirst = true;
	korean.isDefault = true;
	const PresetUsersLine line = PresetUsersText(korean, "기본값");
	CHECK(line.text == "기본값, 재즈, OST");
	CHECK(line.text.substr(line.boldFrom, line.boldTo - line.boldFrom) == "재즈");
}

} // namespace

void RunPresetUsersTests() {
	PickedPlaylistsAreNamedAndTheDefaultIsSaid();
	TheDefaultIsSaidBeforeTheNames();
	WhatTheActivePlaylistShowsIsBold();
	NoneIsInNoRow();
	PresetsAreFoundAsThePanelsFindThem();
	ARowNotSavedHasNoPlaylists();
	OnePresetForAllIgnoresThePicks();
	NoDefaultLeavesTheRestOut();
	ChosenRowsWinUntilApply();
	ManyNamesAreShortened();
}
