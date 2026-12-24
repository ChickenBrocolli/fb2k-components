#include "check.h"

#include <string>

#include "columns/playlist_columns.h"

namespace {

ColumnLayout Layout(std::vector<ColumnLayout::Column> columns) {
	ColumnLayout layout;
	layout.columns = std::move(columns);
	return layout;
}

const ColumnLayout kPanel = Layout({ { "Track", 50 }, { "Title", 300 }, { "Duration", 70 } });
const ColumnLayout kOwn = Layout({ { "Title", 300 }, { "Bitrate", 80 } });

// A panel as PlaylistView drives the rules: what it shows, for a playlist with or without its own columns.
struct Panel {
	DefaultColumns defaults;
	ColumnLayout shown = kPanel;
	bool on;

	explicit Panel(bool saved) : defaults(saved), on(saved) {}

	void Enter(const std::optional<ColumnLayout>& own) {
		if (!on) return;
		defaults.TurnOn(shown);
		shown = own ? *own : *defaults.layout;
	}
	void Take(bool nowOn, bool saved, const std::optional<ColumnLayout>& own) {
		const bool was = std::exchange(on, nowOn);
		if (const std::optional<ColumnLayout> back = defaults.TakeSetting(nowOn, saved)) shown = *back;
		if (on && !was) Enter(own);
	}
	ColumnLayout Saved() const { return defaults.PanelLayout(shown); }
};

void TryingTheSettingOffKeepsTheDefault() {
	Panel panel(true);
	panel.Enter(kOwn);
	CHECK(SameColumnLayout(panel.shown, kOwn));
	panel.Take(false, true, kOwn);
	// The panel goes on with the columns it shows, and what it saves meanwhile is the default.
	CHECK(SameColumnLayout(panel.shown, kOwn));
	CHECK(SameColumnLayout(panel.Saved(), kPanel));
	// Cancel, the box ticked again, or Cancel after Reset.
	panel.Take(true, true, kOwn);
	CHECK(SameColumnLayout(panel.Saved(), kPanel));
	panel.Enter(std::nullopt);
	CHECK(SameColumnLayout(panel.shown, kPanel));
}

void SavingTheSettingOffMakesTheShownColumnsTheDefault() {
	Panel panel(true);
	panel.Enter(kOwn);
	panel.Take(false, true, kOwn);
	panel.Take(false, false, kOwn);
	CHECK(SameColumnLayout(panel.shown, kOwn));
	CHECK(SameColumnLayout(panel.Saved(), kOwn));
	panel.Take(true, false, std::nullopt);
	CHECK(SameColumnLayout(panel.Saved(), kOwn));

	// Imported settings turn it off with nothing tried first.
	Panel imported(true);
	imported.Enter(kOwn);
	imported.Take(false, false, kOwn);
	CHECK(SameColumnLayout(imported.Saved(), kOwn));
}

void TryingTheSettingOnBringsThePanelsColumnsBack() {
	Panel panel(false);
	panel.Take(true, false, kOwn);
	CHECK(SameColumnLayout(panel.shown, kOwn));
	CHECK(SameColumnLayout(panel.Saved(), kPanel));
	panel.Take(false, false, kOwn);
	CHECK(SameColumnLayout(panel.shown, kPanel));
	CHECK(SameColumnLayout(panel.Saved(), kPanel));

	// Saved on, then tried off: the default stays, as for a setting that was on from the start.
	panel.Take(true, false, kOwn);
	panel.Take(true, true, kOwn);
	panel.Take(false, true, kOwn);
	CHECK(SameColumnLayout(panel.Saved(), kPanel));
}

// Track columns with 840 pixels of room.
std::vector<int> WidthsOnScreen(const ColumnLayout& layout, const std::string& locked) {
	std::vector<float> weights;
	std::vector<std::optional<int>> fixed;
	for (const ColumnLayout::Column& column : layout.columns) {
		weights.push_back(column.width.value);
		fixed.push_back(column.name == locked ? std::optional<int>(static_cast<int>(column.width.value + 0.5f)) : std::nullopt);
	}
	return FitColumnWidths(weights, fixed, 840, 16);
}

ColumnLayout Fitted(const ColumnLayout& layout) {
	return WithFittedWidths(layout, std::vector<std::optional<int>>(layout.columns.size()), 840, 16, 96);
}

void LockingAColumnChangesNoWidthInAnyPlaylist() {
	for (const ColumnLayout& layout : { kPanel, Layout({ { "Title", 100 }, { "Track", 90 }, { "Artist", 77 } }) }) {
		const std::vector<int> before = WidthsOnScreen(layout, "");
		const ColumnLayout after = Fitted(layout);
		CHECK(WidthsOnScreen(after, "Track") == before);
		CHECK(WidthsOnScreen(after, "") == before);
	}
	CHECK(WidthsOnScreen(kPanel, "Track") != WidthsOnScreen(kPanel, ""));
}

void TakingScreenWidthsIsNoChangeOfTheUsers() {
	const ColumnLayout after = Fitted(kPanel);
	CHECK(!SameColumnLayout(after, kPanel));
	std::optional<ColumnLayout> onEnter = kPanel;
	TakeScreenWidths(onEnter, kPanel, after, Fitted);
	CHECK(onEnter && SameColumnLayout(*onEnter, after));

	// A playlist with its own columns is shown: the default keeps its columns, at the widths it has on screen.
	std::optional<ColumnLayout> base = kPanel;
	TakeScreenWidths(base, kOwn, Fitted(kOwn), Fitted);
	CHECK(base && SameColumnLayout(*base, after));

	// A column the user changed before is still a change.
	ColumnLayout changed = kPanel;
	changed.columns[0].width = { 120 };
	std::optional<ColumnLayout> entered = kPanel;
	TakeScreenWidths(entered, changed, Fitted(changed), Fitted);
	CHECK(entered && !SameColumnLayout(*entered, Fitted(changed)));

	std::optional<ColumnLayout> none;
	TakeScreenWidths(none, kPanel, after, Fitted);
	CHECK(!none);
}

// A panel with no room for its track columns shows them with a few pixels or none. Nothing takes those as widths: not
// the columns it shows, its default, the layout on entering the playlist, nor the columns a playlist remembers.
void APanelWithoutRoomReadsNoWidths() {
	for (const int available : { -40, 0, 3, 3 * 16 - 1 }) {
		const auto fitted = [available](const ColumnLayout& layout) {
			return WithFittedWidths(layout, std::vector<std::optional<int>>(layout.columns.size()), available, 16, 96);
		};
		const ColumnLayout shown = fitted(kPanel);
		CHECK(SameColumnLayout(shown, kPanel));
		std::optional<ColumnLayout> base = kPanel;
		TakeScreenWidths(base, kPanel, shown, fitted);
		CHECK(base && SameColumnLayout(*base, kPanel));
		ColumnLayout changed = kPanel;
		changed.columns[0].width = { 120 };
		std::optional<ColumnLayout> entered = changed;
		TakeScreenWidths(entered, kPanel, shown, fitted);
		CHECK(entered && SameColumnLayout(*entered, changed));
	}
	CHECK(!CanReadFittedWidths(3, 3 * 16 - 1, 16));
	CHECK(CanReadFittedWidths(3, 3 * 16, 16));
	CHECK(!CanReadFittedWidths(0, 0, 16));
}

void FittedWidthsAreSavedAt96Dpi() {
	const ColumnLayout layout = Layout({ { "Track", 100 }, { "Title", 300 } });
	const ColumnLayout fitted = WithFittedWidths(layout, { std::nullopt, std::nullopt }, 800, 16, 192);
	CHECK(fitted.columns[0].width.value == 100);
	CHECK(fitted.columns[1].width.value == 300);
	const ColumnLayout locked = WithFittedWidths(layout, { 100, std::nullopt }, 800, 16, 96);
	CHECK(locked.columns[0].width.value == 100);
	CHECK(locked.columns[1].width.value == 700);
	CHECK(SameColumnLayout(WithFittedWidths(layout, { std::nullopt, std::nullopt }, 0, 16, 96), layout));
}

} // namespace

void RunPlaylistColumnsTests() {
	TryingTheSettingOffKeepsTheDefault();
	SavingTheSettingOffMakesTheShownColumnsTheDefault();
	TryingTheSettingOnBringsThePanelsColumnsBack();
	LockingAColumnChangesNoWidthInAnyPlaylist();
	TakingScreenWidthsIsNoChangeOfTheUsers();
	APanelWithoutRoomReadsNoWidths();
	FittedWidthsAreSavedAt96Dpi();
}
