#pragma once

#include <optional>
#include <vector>

#include "columns/column_def.h"
#include "columns/column_fit.h"

// The rules of columns per playlist (ViewSettings::columnsPerPlaylist, PlaylistView::EnterPlaylistColumns).
// Standard library only, so the unit tests build without the foobar2000 SDK.

// The panel's default columns, which playlists without columns of their own show. The panels show the setting before it
// is saved (ShowPreferencesPreview), so it can go off and on again with nothing saved: the default outlives that, and
// only the setting saved as off gives it up for the columns on screen.
class DefaultColumns {
public:
	explicit DefaultColumns(bool savedOn) : m_savedOn(savedOn) {}

	// None while the setting is off, in the panels and as saved.
	std::optional<ColumnLayout> layout;

	// The panel begins to show columns per playlist.
	void TurnOn(const ColumnLayout& shown) {
		if (!layout) layout = shown;
	}

	// Called whenever the panel took its settings: whether it shows columns per playlist now, and whether that is saved.
	// Returns the columns to show in place of those on screen, when the setting was only tried and never saved.
	std::optional<ColumnLayout> TakeSetting(bool on, bool savedOn) {
		const bool wasSavedOn = std::exchange(m_savedOn, savedOn);
		if (on || savedOn) return std::nullopt;
		std::optional<ColumnLayout> kept = std::exchange(layout, std::nullopt);
		return wasSavedOn ? std::nullopt : kept;
	}

	// The panel's own layout, as it saves it.
	const ColumnLayout& PanelLayout(const ColumnLayout& shown) const { return layout ? *layout : shown; }

private:
	bool m_savedOn;
};

// Whether the widths of this many track columns that fill the panel can be read back from the screen as their
// proportions: only with room for each column's minimum. In less, down to none, they get a few pixels or nothing, and
// what is saved is all that still says how wide they are.
inline bool CanReadFittedWidths(size_t columns, int available, int minimum) {
	return available > 0 && static_cast<size_t>(available) >= columns * static_cast<size_t>(minimum);
}

// The layout with the widths its track columns get on screen while they fill the panel (FitColumnWidths). They are the
// same proportions, and a column locked from now on keeps the width it had. The layout as it is where those widths say
// nothing (CanReadFittedWidths). The widths and minimum are in screen pixels at dpi.
inline ColumnLayout WithFittedWidths(ColumnLayout layout, const std::vector<std::optional<int>>& locked, int available, int minimum, int dpi) {
	if (!CanReadFittedWidths(layout.columns.size(), available, minimum)) return layout;
	std::vector<float> weights;
	for (const ColumnLayout::Column& column : layout.columns) weights.push_back(column.width.value);
	const std::vector<int> widths = FitColumnWidths(weights, locked, available, minimum);
	for (size_t index = 0; index < widths.size(); ++index) layout.columns[index].width = { widths[index] * 96.f / static_cast<float>(dpi) };
	return layout;
}

// The columns on screen took their screen widths as their proportions (before, after), which is no change of the user's.
// A layout kept beside them that was the same stays the same, and another one takes the widths it has on screen itself.
template <typename Fitted>
void TakeScreenWidths(std::optional<ColumnLayout>& kept, const ColumnLayout& before, const ColumnLayout& after, const Fitted& fitted) {
	if (kept) kept = SameColumnLayout(*kept, before) ? after : fitted(*kept);
}
