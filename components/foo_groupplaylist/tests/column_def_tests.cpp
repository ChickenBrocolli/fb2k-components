#include <optional>
#include <string>
#include <vector>

#include "check.h"
#include "columns/column_def.h"

namespace {

void AColumnListSurvivesSerializeAndParse() {
	const std::vector<ColumnDef> defs = {
		{ "Gain", "%replaygain_track_gain%", ColumnAlignment::Right, 75 },
		{ "Mood", "$if(%mood%,%mood%,none)", ColumnAlignment::Center, 120.5f },
		{ "Plain", "", ColumnAlignment::Left, 40 },
	};
	const std::vector<ColumnDef> parsed = ParseColumnDefs(SerializeColumnDefs(defs));
	CHECK(parsed.size() == 3);
	if (parsed.size() != 3) return;
	CHECK(parsed[0].name == "Gain");
	CHECK(parsed[0].pattern == "%replaygain_track_gain%");
	CHECK(parsed[0].alignment == ColumnAlignment::Right);
	CHECK(parsed[0].width.value == 75);
	CHECK(parsed[1].pattern == "$if(%mood%,%mood%,none)");
	CHECK(parsed[1].alignment == ColumnAlignment::Center);
	CHECK(parsed[1].width.value == 120.5f);
	CHECK(parsed[2].name == "Plain");
	CHECK(parsed[2].pattern.empty());
	CHECK(parsed[2].alignment == ColumnAlignment::Left);
}

void AColumnLayoutSurvivesSerializeAndParse() {
	ColumnLayout layout;
	layout.infoWidth = { 0 };
	layout.columns = { { "Track", 50 }, { "Title / track artist", 300.25f }, { "Duration", 70 } };
	layout.places = { 2, 0 };
	const std::optional<ColumnLayout> parsed = ParseColumnLayout(SerializeColumnLayout(layout));
	CHECK(parsed.has_value());
	if (!parsed) return;
	// The cover column follows the cover size, so no width of its own is saved: 0, which older versions read as none.
	CHECK(SerializeColumnLayout(layout).rfind("layout\t0\t", 0) == 0);
	// A zero width is not a width: the default stays.
	CHECK(parsed->infoWidth == ColumnLayout{}.infoWidth);
	CHECK(parsed->columns.size() == 3);
	CHECK(parsed->columns[1].name == "Title / track artist");
	CHECK(parsed->columns[1].width.value == 300.25f);
	CHECK(parsed->places.cover == 2 && parsed->places.info == 0);
	CHECK(!ParseColumnLayout("").has_value());
	CHECK(!ParseColumnLayout("Track\t50\n").has_value());
	// A layout an older version saved with a cover width reads the same.
	const std::optional<ColumnLayout> old = ParseColumnLayout("layout\t150.5\t0\t2\t0\nTrack\t50\nTitle / track artist\t300.25\nDuration\t70\n");
	CHECK(old && SameColumnLayout(*old, *parsed));
}

void AnUntouchedLayoutComparesEqual() {
	ColumnLayout a;
	a.columns = { { "Track", 50 }, { "Title", 300 } };
	ColumnLayout b = a;
	b.columns[1].width = { 300.3f };
	CHECK(SameColumnLayout(a, b));
	b.columns[1].width = { 301 };
	CHECK(!SameColumnLayout(a, b));
	b = a;
	std::swap(b.columns[0], b.columns[1]);
	CHECK(!SameColumnLayout(a, b));
	b = a;
	b.places = { 1, 0 };
	CHECK(!SameColumnLayout(a, b));
}

void AnEmptyTextParsesToNoColumns() {
	CHECK(ParseColumnDefs("").empty());
}

void ATabOrLineBreakInsideAFieldBecomesASpace() {
	const std::vector<ColumnDef> parsed = ParseColumnDefs(SerializeColumnDefs({ { "Two\twords", "a\nb", ColumnAlignment::Left, 50 } }));
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK(parsed[0].name == "Two words");
	CHECK(parsed[0].pattern == "a b");
}

// A name typed with a tab goes through FieldText first, so the saved column and the layouts that show it have one name.
void ANameWithATabStaysOneName() {
	const std::string name = FieldText("Two\twords");
	const std::vector<ColumnDef> parsed = ParseColumnDefs(SerializeColumnDefs({ { name, "a", ColumnAlignment::Left, 50 } }));
	CHECK(parsed.size() == 1 && parsed[0].name == name);
	CHECK(FieldText("a\r\nb\t") == "a  b ");
	CHECK(FieldText("") == "");
}

// Each name changes once: columns swap names, and one takes the name another leaves.
void RenamedColumnsKeepTheirPlaces() {
	ColumnLayout layout;
	layout.columns = { { "A", { 10 } }, { "B", { 20 } }, { "C", { 30 } }, { "D", { 40 } } };
	const std::vector<std::pair<std::string, std::string>> renames = { { "A", "B" }, { "B", "A" }, { "C", "New" } };
	ColumnLayout wanted = layout;
	wanted.columns[0].name = "B";
	wanted.columns[1].name = "A";
	wanted.columns[2].name = "New";
	RenameColumns(layout, renames);
	CHECK(SameColumnLayout(layout, wanted));
	CHECK(ColumnNameNow("D", renames) == "D");
	CHECK(ColumnNameNow("a", renames) == "a");
}

void AMalformedLineIsSkippedAndTheRestIsKept() {
	const std::vector<ColumnDef> parsed = ParseColumnDefs("broken line\n\t%title%\t0\t50\nGood\t%title%\t2\t60\n");
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK(parsed[0].name == "Good");
	CHECK(parsed[0].alignment == ColumnAlignment::Right);
	CHECK(parsed[0].width.value == 60);
}

void ABadWidthOrAlignmentFallsBackToADefault() {
	const std::vector<ColumnDef> parsed = ParseColumnDefs("Odd\t%title%\t9\tzero\n");
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK(parsed[0].alignment == ColumnAlignment::Left);
	CHECK(parsed[0].width.value == 100);
}

void TheShowInMenuFlagSurvivesARoundTrip() {
	std::vector<ColumnDef> defs = { { "Shown", "%title%", ColumnAlignment::Left, 50 }, { "Hidden", "%artist%", ColumnAlignment::Left, 50 } };
	defs[1].showInMenu = false;
	const std::vector<ColumnDef> parsed = ParseColumnDefs(SerializeColumnDefs(defs));
	CHECK(parsed.size() == 2);
	if (parsed.size() != 2) return;
	CHECK(parsed[0].showInMenu);
	CHECK(!parsed[1].showInMenu);
}

// Older lists have four fields per column, without the flag.
void AnOldColumnLineIsShownInTheMenu() {
	const std::vector<ColumnDef> parsed = ParseColumnDefs("Gain\t%replaygain_track_gain%\t1\t75\n");
	CHECK(parsed.size() == 1);
	if (parsed.size() != 1) return;
	CHECK(parsed[0].showInMenu);
}

void AListOfColumnNamesSurvivesARoundTrip() {
	const std::vector<std::string> names = { "Track gain", "Album gain", "File path" };
	CHECK(ParseColumnNames(SerializeColumnNames(names)) == names);
	CHECK(ParseColumnNames("").empty());
}

void OnlyTheNamedBuiltInColumnsLeaveTheMenu() {
	const std::vector<ColumnDef> defs = BuiltInColumnDefsForMenu({ "Track gain", "No such column" });
	CHECK(defs.size() == BuiltInColumnDefs().size());
	for (const ColumnDef& def : defs) CHECK(def.showInMenu == (def.name != "Track gain"));
}

void ANewInstallationHasNoCustomColumns() {
	CHECK(DefaultCustomColumnDefs().empty());
	CHECK(ParseColumnDefs(SerializeColumnDefs(DefaultCustomColumnDefs())).empty());
}

void CustomColumnsSurviveARoundTrip() {
	const std::vector<ColumnDef> defaults = {
		{ "Time", "%length%", ColumnAlignment::Center, 70 },
		{ "P", "$if(%isplaying%, $char(9654))", ColumnAlignment::Right, 28 },
	};
	const std::vector<ColumnDef> parsed = ParseColumnDefs(SerializeColumnDefs(defaults));
	CHECK(parsed.size() == defaults.size());
	for (size_t index = 0; index < parsed.size() && index < defaults.size(); ++index) {
		CHECK(parsed[index].name == defaults[index].name);
		CHECK(parsed[index].pattern == defaults[index].pattern);
	}
}

std::vector<ColumnDef> Named(const std::vector<std::string>& names) {
	std::vector<ColumnDef> defs;
	for (const std::string& name : names) defs.push_back({ name, "", ColumnAlignment::Left, 50 });
	return defs;
}

void DistinctNamesPassTheNameCheck() {
	CHECK(CheckColumnNames(Named({ "Gain", "Mood" }), { "Title", "Artist" }).problem == ColumnNameProblem::None);
	CHECK(CheckColumnNames({}, { "Title" }).problem == ColumnNameProblem::None);
}

void AnEmptyOrBlankNameIsReported() {
	const ColumnNameCheck empty = CheckColumnNames(Named({ "Gain", "" }), {});
	CHECK(empty.problem == ColumnNameProblem::Empty);
	CHECK(empty.index == 1);
	CHECK(CheckColumnNames(Named({ "   " }), {}).problem == ColumnNameProblem::Empty);
}

void ARepeatedNameIsReportedAtItsSecondUse() {
	const ColumnNameCheck check = CheckColumnNames(Named({ "Gain", "Mood", "Gain" }), {});
	CHECK(check.problem == ColumnNameProblem::Duplicate);
	CHECK(check.index == 2);
}

void ANameOfABuiltInColumnIsReported() {
	const ColumnNameCheck check = CheckColumnNames(Named({ "Mood", "Title" }), { "Title", "Artist" });
	CHECK(check.problem == ColumnNameProblem::BuiltIn);
	CHECK(check.index == 1);
}

void TheShippedColumnNamesDoNotCollide() {
	std::vector<std::string> builtInNames;
	for (const ColumnDef& def : BuiltInColumnDefs()) builtInNames.push_back(def.name);
	CHECK(CheckColumnNames(DefaultCustomColumnDefs(), builtInNames).problem == ColumnNameProblem::None);
	CHECK(CheckColumnNames(BuiltInColumnDefs(), {}).problem == ColumnNameProblem::None);
}

// The user can delete any custom column, so a new panel must not depend on one.
void ANewPanelShowsOnlyBuiltInColumns() {
	CHECK(!DefaultColumnLayout().columns.empty());
	for (const ColumnLayout::Column& column : DefaultColumnLayout().columns) {
		bool found = false;
		for (const ColumnDef& def : BuiltInColumnDefs()) found = found || def.name == column.name;
		CHECK(found);
	}
}

// A new panel shows the heart, as most players do, just before the length at the right end.
void ANewPanelShowsTheLikeColumnBeforeTheLength() {
	std::vector<std::string> names;
	for (const ColumnLayout::Column& column : DefaultColumnLayout().columns) names.push_back(column.name);
	CHECK((names == std::vector<std::string>{ "Playing", "Track", "Title", "Like", "Duration" }));
}

void ACustomColumnNamedLikeABuiltInIsRenamedAndKept() {
	const std::vector<ColumnDef> renamed = RenameClashingColumns(
		{ { "Mood", "%mood%", ColumnAlignment::Left, 50 }, { "Bitrate", "%bitrate%k", ColumnAlignment::Center, 60 } },
		{ "Title", "Bitrate" });
	CHECK(renamed.size() == 2);
	if (renamed.size() != 2) return;
	CHECK(renamed[0].name == "Mood");
	CHECK(renamed[1].name == "Bitrate (custom)");
	CHECK(renamed[1].pattern == "%bitrate%k");
	CHECK(renamed[1].alignment == ColumnAlignment::Center);
	CHECK(renamed[1].width.value == 60);
}

void ARenameNeverLandsOnATakenName() {
	const std::vector<std::string> reserved = { "Bitrate" };
	const std::vector<ColumnDef> renamed = RenameClashingColumns(Named({ "Bitrate", "Bitrate (custom)" }), reserved);
	CHECK(renamed.size() == 2);
	CHECK(CheckColumnNames(renamed, reserved).problem == ColumnNameProblem::None);
	if (renamed.size() != 2) return;
	CHECK(renamed[1].name == "Bitrate (custom)");
}

void ColumnsWithoutAClashStayAsTheyAre() {
	const std::vector<ColumnDef> renamed = RenameClashingColumns(Named({ "Gain", "Gain_A" }), { "Track gain", "Album gain" });
	CHECK(renamed.size() == 2);
	if (renamed.size() != 2) return;
	CHECK(renamed[0].name == "Gain");
	CHECK(renamed[1].name == "Gain_A");
}

void RenamingClashesASecondTimeChangesNothing() {
	const std::vector<std::string> reserved = { "Bitrate", "Title" };
	const std::vector<ColumnDef> once = RenameClashingColumns(Named({ "Bitrate", "Mood", "Title" }), reserved);
	const std::vector<ColumnDef> twice = RenameClashingColumns(once, reserved);
	CHECK(once.size() == twice.size());
	for (size_t index = 0; index < once.size() && index < twice.size(); ++index) {
		CHECK(once[index].name == twice[index].name);
	}
}

const ColumnDef* Named(const std::vector<ColumnDef>& defs, const std::string& name) {
	for (const ColumnDef& def : defs) {
		if (def.name == name) return &def;
	}
	return nullptr;
}

void AnEditedBuiltInColumnSurvivesSavingAndLoading() {
	const BuiltInColumnEdit edit = { "Title", "Song", "%title% [%subtitle%]", ColumnAlignment::Center };
	const std::vector<BuiltInColumnEdit> loaded = ParseBuiltInEdits(SerializeBuiltInEdits({ edit }));
	CHECK(SerializeBuiltInEdits({ edit }) == "Title\tSong\t%title% [%subtitle%]\t1\n");
	CHECK(loaded.size() == 1);
	CHECK(!loaded.empty() && loaded[0].name == "Title" && loaded[0].title == "Song");
	CHECK(!loaded.empty() && loaded[0].pattern == "%title% [%subtitle%]" && loaded[0].alignment == ColumnAlignment::Center);
	CHECK(ParseBuiltInEdits("Title\tSong\n\t\tx\t0\n").empty());
}

void OnlyChangedBuiltInColumnsAreKept() {
	const std::vector<ColumnDef> originals = BuiltInColumnDefs();
	std::vector<ColumnDef> defs = originals;
	CHECK(BuiltInEditsFrom(originals, defs).empty());
	for (ColumnDef& def : defs) {
		if (def.name == "Artist") def.alignment = ColumnAlignment::Right;
	}
	const std::vector<BuiltInColumnEdit> edits = BuiltInEditsFrom(originals, defs);
	CHECK(edits.size() == 1 && edits[0].name == "Artist");
}

void EditsReachTheirColumnOnly() {
	const BuiltInColumnEdit title = { "Title", "Song", "%title% [%subtitle%]", ColumnAlignment::Left };
	const BuiltInColumnEdit rating = { "Rating", "", "%rating%", ColumnAlignment::Right };
	const BuiltInColumnEdit duration = { "Duration", "", "%length_seconds%", ColumnAlignment::Left };
	const BuiltInColumnEdit unknown = { "No such column", "", "%x%", ColumnAlignment::Left };
	const std::vector<ColumnDef> defs = ApplyBuiltInEdits(BuiltInColumnDefs(), { title, rating, duration, unknown });
	CHECK(defs.size() == BuiltInColumnDefs().size());
	const ColumnDef* shown = Named(defs, "Title");
	CHECK(shown && shown->title == "Song" && shown->pattern == "%title% [%subtitle%]");
	const ColumnDef* stars = Named(defs, "Rating");
	CHECK(stars && stars->pattern.empty() && stars->alignment == ColumnAlignment::Left);
	const ColumnDef* length = Named(defs, "Duration");
	CHECK(length && length->pattern == "%length%" && length->alignment == ColumnAlignment::Left);
	const ColumnDef* artist = Named(defs, "Artist");
	CHECK(artist && artist->title.empty() && artist->pattern == "%artist%");
	CHECK(!Named(defs, "No such column"));
}

void AGivenNameAloneCountsAsAnEdit() {
	const ColumnDef original = *Named(BuiltInColumnDefs(), "Album");
	ColumnDef renamed = original;
	CHECK(!IsEditedBuiltIn(renamed, original));
	renamed.title = "Record";
	CHECK(IsEditedBuiltIn(renamed, original));
}

std::vector<std::string> NamesIn(const std::vector<ColumnDef>& defs) {
	std::vector<std::string> names;
	for (const ColumnDef& def : defs) names.push_back(def.name);
	return names;
}

void ColumnsFollowTheUsersOrderAndUnnamedOnesComeAfter() {
	const std::vector<ColumnDef> defs = {
		{ "Track", "%tracknumber%", ColumnAlignment::Right, 50 },
		{ "Title", "%title%", ColumnAlignment::Left, 300 },
		{ "Artist", "%artist%", ColumnAlignment::Left, 200 },
		{ "Mine", "%mine%", ColumnAlignment::Left, 100 },
	};
	const std::vector<std::string> asListed = { "Track", "Title", "Artist", "Mine" };
	CHECK(NamesIn(OrderColumnDefs(defs, {})) == asListed);
	const std::vector<std::string> moved = { "Mine", "Title", "Track", "Artist" };
	CHECK(NamesIn(OrderColumnDefs(defs, moved)) == moved);
	// "Artist" and "Mine" are not named: a column of a later version, or one from a settings file.
	const std::vector<std::string> partly = { "Title", "Track", "Artist", "Mine" };
	CHECK(NamesIn(OrderColumnDefs(defs, { "Title", "Gone", "Track" })) == partly);
	// A name given twice places its column once, and the column keeps what it is.
	const std::vector<ColumnDef> twice = OrderColumnDefs(defs, { "Title", "Title" });
	CHECK(twice.size() == defs.size());
	CHECK(twice[0].pattern == "%title%");
}

} // namespace

void RunColumnDefTests() {
	ColumnsFollowTheUsersOrderAndUnnamedOnesComeAfter();
	AColumnListSurvivesSerializeAndParse();
	AColumnLayoutSurvivesSerializeAndParse();
	AnUntouchedLayoutComparesEqual();
	AnEmptyTextParsesToNoColumns();
	ATabOrLineBreakInsideAFieldBecomesASpace();
	AMalformedLineIsSkippedAndTheRestIsKept();
	ABadWidthOrAlignmentFallsBackToADefault();
	ANewInstallationHasNoCustomColumns();
	CustomColumnsSurviveARoundTrip();
	TheShowInMenuFlagSurvivesARoundTrip();
	AnOldColumnLineIsShownInTheMenu();
	AListOfColumnNamesSurvivesARoundTrip();
	OnlyTheNamedBuiltInColumnsLeaveTheMenu();
	DistinctNamesPassTheNameCheck();
	AnEmptyOrBlankNameIsReported();
	ARepeatedNameIsReportedAtItsSecondUse();
	ANameOfABuiltInColumnIsReported();
	TheShippedColumnNamesDoNotCollide();
	ANewPanelShowsOnlyBuiltInColumns();
	ANewPanelShowsTheLikeColumnBeforeTheLength();
	ACustomColumnNamedLikeABuiltInIsRenamedAndKept();
	ARenameNeverLandsOnATakenName();
	ColumnsWithoutAClashStayAsTheyAre();
	RenamingClashesASecondTimeChangesNothing();
	AnEditedBuiltInColumnSurvivesSavingAndLoading();
	ANameWithATabStaysOneName();
	RenamedColumnsKeepTheirPlaces();
	OnlyChangedBuiltInColumnsAreKept();
	EditsReachTheirColumnOnly();
	AGivenNameAloneCountsAsAnEdit();
}
