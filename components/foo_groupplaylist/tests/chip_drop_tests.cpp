#include "check.h"

#include <vector>

#include "preset_editor/chip_drop.h"

namespace {

// An open header row: its line's box with two chips, its right end's box under it with one chip against the right edge.
// Below it a closed row. The numbers are those of HeaderLines.
std::vector<ChipTarget> OpenRowAndClosedRow() {
	return {
		{ 0, true, false, { 10, 10, 210, 50 }, 2, { { 20, 20, 60, 40 }, { 64, 20, 124, 40 } } },
		{ 1, true, false, { 10, 58, 210, 98 }, 1, { { 160, 68, 200, 88 } } },
		{ 2, true, false, { 0, 110, 240, 146 }, 3, {}, true },
	};
}

std::vector<PresetLine> HeaderLines() {
	return { { PresetLineKind::Header, "%artist% - %album%" }, { PresetLineKind::HeaderEnd, "%gp_tracks%" }, { PresetLineKind::Header, "%date%" },
		{ PresetLineKind::HeaderEnd, "" } };
}

// Chips put in a line, and a chip of a line moved to another place, by the numbers of the lines.
std::optional<size_t> PutIn(std::vector<PresetLine>& lines, ChipDrop drop, std::vector<PatternChip> chips) {
	return PutChips(lines[drop.line].pattern, drop.place, std::move(chips));
}

std::optional<size_t> Move(std::vector<PresetLine>& lines, ChipSpot from, ChipDrop drop) {
	return MoveChip(lines[from.line].pattern, from.chip, lines[drop.line].pattern, drop.place);
}

void AChipGoesInTheBoxUnderThePointer() {
	const std::vector<ChipTarget> targets = OpenRowAndClosedRow();
	const PatternChip chip = FieldChip("genre");
	CHECK((ChipDropAt(targets, 30, 30, chip, std::nullopt) == ChipDrop{ 0, 0 }));
	CHECK((ChipDropAt(targets, 50, 30, chip, std::nullopt) == ChipDrop{ 0, 1 }));
	CHECK((ChipDropAt(targets, 200, 30, chip, std::nullopt) == ChipDrop{ 0, 2 }));
	// The right end's box takes it though the line's box is the one picked.
	CHECK((ChipDropAt(targets, 30, 78, chip, std::nullopt) == ChipDrop{ 1, 0 }));
	CHECK((ChipDropAt(targets, 195, 78, chip, std::nullopt) == ChipDrop{ 1, 1 }));
}

void AClosedRowTakesAChipAfterItsLast() {
	const std::vector<ChipTarget> targets = OpenRowAndClosedRow();
	CHECK((ChipDropAt(targets, 5, 120, FieldChip("genre"), std::nullopt) == ChipDrop{ 2, 3 }));
	CHECK((ChipDropAt(targets, 235, 145, FieldChip("genre"), std::nullopt) == ChipDrop{ 2, 3 }));
}

void OnlyAClosedRowThatTakesTheChipOpens() {
	std::vector<ChipTarget> targets = OpenRowAndClosedRow();
	const auto opens = [&](int x, int y) { return ClosedLineOf(targets, ChipDropAt(targets, x, y, FieldChip("genre"), std::nullopt)); };
	CHECK(opens(5, 120) == size_t{ 2 });
	CHECK(!opens(30, 30));
	CHECK(!opens(30, 78));
	CHECK(!opens(30, 54));
	targets[2].inCode = true;
	CHECK(!opens(5, 120));
}

void BetweenTheTargetsNothingIsDropped() {
	const std::vector<ChipTarget> targets = OpenRowAndClosedRow();
	CHECK(!ChipDropAt(targets, 30, 54, FieldChip("genre"), std::nullopt));
	CHECK(!ChipDropAt(targets, 210, 30, FieldChip("genre"), std::nullopt));
	CHECK(!ChipDropAt(targets, 30, 146, FieldChip("genre"), std::nullopt));
	CHECK(!ChipDropAt({}, 30, 30, FieldChip("genre"), std::nullopt));
}

// Chips on two rows of a box: a point just below a row is still that row's.
void AChipGoesInTheRowOfChipsUnderThePointer() {
	const std::vector<ChipTarget> targets = { { 0, true, false, { 0, 0, 100, 60 }, 3, { { 10, 10, 50, 25 }, { 54, 10, 90, 25 }, { 10, 30, 50, 45 } } } };
	CHECK((ChipDropAt(targets, 95, 28, FieldChip("genre"), std::nullopt) == ChipDrop{ 0, 2 }));
	CHECK((ChipDropAt(targets, 95, 40, FieldChip("genre"), std::nullopt) == ChipDrop{ 0, 3 }));
	CHECK((ChipDropAt(targets, 5, 2, FieldChip("genre"), std::nullopt) == ChipDrop{ 0, 0 }));
}

void ALineEditedAsCodeTakesNoChip() {
	std::vector<ChipTarget> targets = OpenRowAndClosedRow();
	targets[1].inCode = targets[2].inCode = true;
	CHECK(!ChipDropAt(targets, 30, 78, FieldChip("genre"), std::nullopt));
	CHECK(!ChipDropAt(targets, 30, 120, FieldChip("genre"), std::nullopt));
	CHECK((ChipDropAt(targets, 30, 30, FieldChip("genre"), std::nullopt) == ChipDrop{ 0, 0 }));
}

// A | would break the cover text line in two.
void ACoverTextLineTakesNoBar() {
	const std::vector<ChipTarget> targets = { { 4, false, false, { 0, 0, 100, 40 }, 1, {} }, { 3, true, false, { 0, 50, 100, 90 }, 1, {} } };
	CHECK(!ChipDropAt(targets, 10, 10, TextChip(" | "), std::nullopt));
	CHECK((ChipDropAt(targets, 10, 10, TextChip(" / "), std::nullopt) == ChipDrop{ 4, 1 }));
	CHECK((ChipDropAt(targets, 10, 60, TextChip(" | "), std::nullopt) == ChipDrop{ 3, 1 }));
}

// A | the line already has moves within it, and still not into another cover text line.
void ABarMovesInsideItsOwnCoverTextLine() {
	const std::vector<ChipTarget> targets = {
		{ 4, false, false, { 0, 0, 200, 40 }, 3, { { 10, 10, 50, 30 }, { 54, 10, 74, 30 }, { 78, 10, 118, 30 } } },
		{ 5, false, false, { 0, 50, 200, 86 }, 1, {} },
	};
	CHECK((ChipDropAt(targets, 5, 20, TextChip(" | "), 4) == ChipDrop{ 4, 0 }));
	CHECK((ChipDropAt(targets, 150, 20, TextChip(" | "), 4) == ChipDrop{ 4, 3 }));
	CHECK(!ChipDropAt(targets, 5, 60, TextChip(" | "), 4));
	std::vector<PresetLine> lines = { { PresetLineKind::CoverText, "%codec%' | '%bitrate%" } };
	CHECK(Move(lines, { 0, 1 }, { 0, 0 }) == size_t{ 0 });
	CHECK(lines[0].pattern == "' | '%codec%%bitrate%");
}

void ADroppedChipGoesInItsLineAndIsSelected() {
	std::vector<PresetLine> lines = HeaderLines();
	CHECK(PutIn(lines, { 1, 1 }, { FieldChip("genre") }) == size_t{ 1 });
	CHECK(lines[1].pattern == "%gp_tracks%[%genre%]");
	CHECK(lines[0].pattern == "%artist% - %album%");
	// In an empty line.
	CHECK(PutIn(lines, { 3, 0 }, { FieldChip("genre") }) == size_t{ 0 });
	CHECK(lines[3].pattern == "[%genre%]");
}

// A separator beside a text joins it: the joined text is the one selected.
void ADroppedTextJoinsTheTextBesideIt() {
	std::vector<PresetLine> lines = HeaderLines();
	CHECK(PutIn(lines, { 0, 2 }, { TextChip("/ ") }) == size_t{ 1 });
	CHECK(lines[0].pattern == "%artist% - / %album%");
}

void AChipMovesToAnotherBox() {
	std::vector<PresetLine> lines = HeaderLines();
	CHECK(Move(lines, { 0, 2 }, { 1, 0 }) == size_t{ 0 });
	CHECK(lines[0].pattern == "%artist% - ");
	CHECK(lines[1].pattern == "%album%%gp_tracks%");
	// The last chip of a line leaves it empty.
	CHECK(Move(lines, { 2, 0 }, { 1, 2 }) == size_t{ 2 });
	CHECK(lines[2].pattern.empty());
	CHECK(lines[1].pattern == "%album%%gp_tracks%%date%");
}

void AChipMovesInsideItsBox() {
	std::vector<PresetLine> lines = HeaderLines();
	CHECK(Move(lines, { 0, 0 }, { 0, 3 }) == size_t{ 2 });
	CHECK(lines[0].pattern == " - %album%%artist%");
	CHECK(Move(lines, { 0, 2 }, { 0, 0 }) == size_t{ 0 });
	CHECK(lines[0].pattern == "%artist% - %album%");
	// Dropped on either side of itself, nothing changes.
	CHECK(Move(lines, { 0, 1 }, { 0, 1 }) == size_t{ 1 });
	CHECK(Move(lines, { 0, 1 }, { 0, 2 }) == size_t{ 1 });
	CHECK(lines[0].pattern == "%artist% - %album%");
}

// The texts on either side of a moved field join once it is gone, and the field still lands where the line showed.
void AFieldMovesFromBetweenTwoTexts() {
	std::vector<PresetLine> lines = { { PresetLineKind::Header, "(a) %date% b %album%" } };
	CHECK(Move(lines, { 0, 1 }, { 0, 4 }) == size_t{ 2 });
	CHECK(lines[0].pattern == "(a)  b %album%%date%");
}

// Rows of 36 with half of 18, 6 apart: two header lines, the first open and 100 tall, then two labels, each line with its
// right end.
struct Rows {
	std::vector<PresetLine> lines = { { PresetLineKind::Header, "a" }, { PresetLineKind::HeaderEnd, "b" }, { PresetLineKind::Header, "c" }, { PresetLineKind::HeaderEnd, "d" },
		{ PresetLineKind::Label, "e" }, { PresetLineKind::LabelEnd, "f" }, { PresetLineKind::Label, "g" }, { PresetLineKind::LabelEnd, "h" } };
	std::vector<std::pair<size_t, ChipRect>> places = { { 0, { 10, 0, 210, 100 } }, { 2, { 10, 106, 210, 142 } }, { 4, { 10, 200, 210, 236 } }, { 6, { 10, 242, 210, 278 } } };

	std::optional<size_t> At(size_t from, int x, int y) const { return RowDropAt(places, lines, from, x, y, 18); }
};

void ARowGoesBeforeTheRowWhoseMiddleIsBelowThePointer() {
	const Rows rows;
	CHECK(rows.At(2, 50, -10) == size_t{ 0 });
	CHECK(rows.At(2, 50, 17) == size_t{ 0 });
	CHECK(rows.At(2, 50, 18) == size_t{ 2 });
	CHECK(rows.At(0, 50, 123) == size_t{ 2 });
	// A row goes with its right end, past the last one of its kind too.
	CHECK(rows.At(0, 50, 124) == size_t{ 4 });
	CHECK(rows.At(0, 50, 159) == size_t{ 4 });
	CHECK(rows.At(4, 50, 261) == size_t{ 8 });
	CHECK(rows.At(6, 50, 210) == size_t{ 4 });
}

void ARowIsDroppedOnlyAmongTheRowsOfItsKind() {
	const Rows rows;
	CHECK(!rows.At(0, 50, 160));
	CHECK(!rows.At(0, 50, 220));
	CHECK(!rows.At(0, 50, -19));
	CHECK(!rows.At(0, 9, 50));
	CHECK(!rows.At(0, 210, 50));
	CHECK(!rows.At(99, 50, 50));
	CHECK(!RowDropAt({}, rows.lines, 0, 50, 50, 18));
}

} // namespace

void RunChipDropTests() {
	ARowGoesBeforeTheRowWhoseMiddleIsBelowThePointer();
	ARowIsDroppedOnlyAmongTheRowsOfItsKind();
	AChipGoesInTheBoxUnderThePointer();
	AClosedRowTakesAChipAfterItsLast();
	OnlyAClosedRowThatTakesTheChipOpens();
	BetweenTheTargetsNothingIsDropped();
	AChipGoesInTheRowOfChipsUnderThePointer();
	ALineEditedAsCodeTakesNoChip();
	ACoverTextLineTakesNoBar();
	ABarMovesInsideItsOwnCoverTextLine();
	ADroppedChipGoesInItsLineAndIsSelected();
	ADroppedTextJoinsTheTextBesideIt();
	AChipMovesToAnotherBox();
	AChipMovesInsideItsBox();
	AFieldMovesFromBetweenTwoTexts();
}
