#include "check.h"

#include <string>
#include <vector>

#include "text/pattern_chips.h"
#include "text/pattern_check.h"

namespace {

using Kind = PatternChip::Kind;

// Kinds and texts of the chips, for short checks: "F:album", "T: - ", "C:$if(...)".
std::vector<std::string> Shape(const std::vector<PatternChip>& chips) {
	std::vector<std::string> shape;
	for (const PatternChip& chip : chips) {
		const char* kind = chip.kind == Kind::Field ? "F:" : chip.kind == Kind::Text ? "T:" : "C:";
		shape.push_back(kind + chip.text);
	}
	return shape;
}

bool SameAfterRoundTrip(const std::string& line) {
	return PatternOfChips(ChipsOfPattern(line)) == line;
}

void FieldsAndTextBecomeChips() {
	CHECK(Shape(ChipsOfPattern("%album artist% - %album%")) == std::vector<std::string>({ "F:album artist", "T: - ", "F:album" }));
	const std::vector<PatternChip> chips = ChipsOfPattern("[%album%][ (%date%)]");
	CHECK(Shape(chips) == std::vector<std::string>({ "F:album", "F:date" }));
	CHECK(chips[0].hidesWhenEmpty && chips[0].before.empty() && chips[0].after.empty());
	CHECK(chips[1].before == " (" && chips[1].after == ")");
	const PatternChip plain = ChipsOfPattern("%album%")[0];
	CHECK(!plain.hidesWhenEmpty);
	CHECK(ChipsOfPattern("").empty());
}

// Quoted text shows without its quotes; '' is a quote.
void QuotedTextIsText() {
	CHECK(Shape(ChipsOfPattern("'['%date%']'")) == std::vector<std::string>({ "T:[", "F:date", "T:]" }));
	CHECK(Shape(ChipsOfPattern("Rock ''n'' Roll")) == std::vector<std::string>({ "T:Rock 'n' Roll" }));
	const std::vector<PatternChip> field = ChipsOfPattern("['('%date%')']");
	CHECK(Shape(field) == std::vector<std::string>({ "F:date" }));
	CHECK(field[0].before == "(" && field[0].after == ")");
	// A quote that is never closed runs to the end.
	CHECK(Shape(ChipsOfPattern("a 'b%c")) == std::vector<std::string>({ "T:a b%c" }));
}

// What chips cannot show stays as it was written, one piece each.
void TheRestIsCode() {
	CHECK(Shape(ChipsOfPattern("$if2(%album%,Unknown) - %title%")) == std::vector<std::string>({ "C:$if2(%album%,Unknown)", "T: - ", "F:title" }));
	CHECK(Shape(ChipsOfPattern("$if($or(%a%,%b%),'(x)',)")) == std::vector<std::string>({ "C:$if($or(%a%,%b%),'(x)',)" }));
	CHECK(Shape(ChipsOfPattern("[%artist% - %title%]")) == std::vector<std::string>({ "C:[%artist% - %title%]" }));
	CHECK(Shape(ChipsOfPattern("[$year(%date%)]")) == std::vector<std::string>({ "C:[$year(%date%)]" }));
	CHECK(Shape(ChipsOfPattern("<<[%date%]>>")) == std::vector<std::string>({ "C:<<", "F:date", "C:>>" }));
	CHECK(Shape(ChipsOfPattern("  // a comment, don't split")) == std::vector<std::string>({ "C:  // a comment, don't split" }));
	// A syntax error leaves the rest of the line as code.
	CHECK(Shape(ChipsOfPattern("%album% - %title")) == std::vector<std::string>({ "F:album", "T: - ", "C:%title" }));
	CHECK(Shape(ChipsOfPattern("$if(%a%,b")) == std::vector<std::string>({ "C:$if(%a%,b" }));
	CHECK(Shape(ChipsOfPattern("[%album%")) == std::vector<std::string>({ "C:[%album%" }));
	CHECK(Shape(ChipsOfPattern("a ] b")) == std::vector<std::string>({ "T:a ", "C:]", "T: b" }));
	CHECK(Shape(ChipsOfPattern("$char")) == std::vector<std::string>({ "C:$char" }));
}

void EveryLineComesBackTheSame() {
	for (const char* line : {
		 "[%album artist%]", "%album% '['%date%']'", "[Disc %discnumber%]", "$if3(%ORIGINALRELEASEDATE%,%RELEASEDATE%,%DATE%)",
		 "$replace(%RELEASEDATE%,'-','/')", "$meta_sep(PUBLISHER,' | ')", "[%album%] <<[%date%]>> >>>%album artist%<<<",
		 "'abc'", "a''b", "  // comment", "%album% - %title", "$if(", "[", "]", "'", "''", "%", "$", "<", "a 'b",
		 "[%artist%]|Year    [%date%]|Codec  [%codec%]", "[ '('%date%')' ]", "$char(8226)", "%%",
	}) {
		CHECK(SameAfterRoundTrip(line));
	}
}

// A chip made or changed in the editor is written in one plain form: text in quotes only where it must be.
void ChangedChipsAreWrittenPlainly() {
	CHECK(PatternOfChips({ FieldChip("album"), TextChip(" - "), FieldChip("date", "(", ")") }) == "[%album%] - ['('%date%')']");
	CHECK(PatternOfChips({ FieldChip("album", "", "", false) }) == "%album%");
	CHECK(PatternOfChip(TextChip("[x] 100% <live> it's")) == "'['x']' 100'%' '<'live'>' it''s");
	CHECK(PatternOfChip(FieldChip("discnumber", "Disc [", "]")) == "[Disc '['%discnumber%']']");
	// Bare ( ) are left out of the result by foobar2000, so they are written in quotes too.
	CHECK(PatternOfChip(FieldChip("date", "Released ", " (y)")) == "[Released %date% '('y')']");
	CHECK(PatternOfChip(TextChip("(Live), ")) == "'('Live')', ");
	CHECK(PatternOfChip(CodeChip("$year(%date%)")) == "$year(%date%)");

	// What the plain form writes reads back as the same chips.
	const std::vector<PatternChip> made = { TextChip("it's [") , FieldChip("date", "<", "%"), TextChip("'") };
	const std::vector<PatternChip> read = ChipsOfPattern(PatternOfChips(made));
	CHECK(Shape(read) == Shape(made));
	CHECK(read[1].before == "<" && read[1].after == "%");

	std::vector<PatternChip> chips = ChipsOfPattern("['('%date%')']");
	chips[0].before = "[";
	chips[0].after = "]";
	ForgetSource(chips[0]);
	CHECK(PatternOfChips(chips) == "['['%date%']']");
}

// A separator put beside a text chip joins it when the line reads back: the joined chip is the selected one, and the
// chips after it keep their own selection.
void TheSelectionFollowsAJoinedTextChip() {
	std::vector<PatternChip> chips = ChipsOfPattern("%artist% - %title%");
	chips.insert(chips.begin() + 2, TextChip("Text"));
	CHECK(ChipAfterReading(chips, 2) == std::optional<size_t>(1));
	CHECK(ChipAfterReading(chips, 1) == std::optional<size_t>(1));
	CHECK(ChipAfterReading(chips, 3) == std::optional<size_t>(2));
	CHECK(ChipAfterReading(chips, 0) == std::optional<size_t>(0));
	CHECK(Shape(ChipsOfPattern(PatternOfChips(chips)))[1] == "T: - Text");
	// Nothing joins: every chip keeps its place.
	const std::vector<PatternChip> plain = { FieldChip("album"), TextChip(" | "), FieldChip("date") };
	for (size_t index = 0; index < plain.size(); ++index) CHECK(ChipAfterReading(plain, index) == std::optional<size_t>(index));
	CHECK(!ChipAfterReading({ TextChip("") }, 0).has_value());
}

// A quote never closed runs to the end of the line, so a chip put after such text would be read as part of the text.
void AChipAfterAnOpenQuoteStaysAChip() {
	std::vector<PatternChip> chips = ChipsOfPattern("it's");
	CHECK(chips.size() == 1 && chips[0].text == "its");
	chips.push_back(FieldChip("date"));
	CHECK(PatternOfChips(chips) == "its[%date%]");
	CHECK(Shape(ChipsOfPattern(PatternOfChips(chips))) == Shape(chips));
	CHECK(ChipAfterReading(chips, 0) == std::optional<size_t>(0));
	CHECK(ChipAfterReading(chips, 1) == std::optional<size_t>(1));

	// Special characters inside the open quote stay text.
	std::vector<PatternChip> special = ChipsOfPattern("%album% '[x] %y%");
	special.push_back(CodeChip("$year(%date%)"));
	CHECK(Shape(ChipsOfPattern(PatternOfChips(special))) == Shape(special));
	CHECK(ChipAfterReading(special, 2) == std::optional<size_t>(2));

	// Before another chip only: at the end of the line, and with its quotes closed, text stays as it was written.
	chips = ChipsOfPattern("[%date%] it's");
	CHECK(PatternOfChips(chips) == "[%date%] it's");
	chips = ChipsOfPattern("'a' ''b''");
	chips.push_back(FieldChip("date"));
	CHECK(PatternOfChips(chips) == "'a' ''b''[%date%]");
}

// Code never closed also runs to the end of the line, so before another chip it is written as quoted text.
void AChipAfterUnclosedCodeStaysAChip() {
	const auto addDate = [](const char* line) {
		std::vector<PatternChip> chips = ChipsOfPattern(line);
		chips.push_back(FieldChip("date"));
		return chips;
	};
	for (const char* line : { ",/%b", "50% off", "%", "%%", "$char", "$5 off", "$if(%a%,b", "[%album% - ", "[%album% 'x", "%album%$if(%a%,'(x)'" }) {
		const std::vector<PatternChip> chips = addDate(line);
		const std::vector<PatternChip> read = ChipsOfPattern(PatternOfChips(chips));
		CHECK(!read.empty() && read.back().kind == Kind::Field && read.back().text == "date");
		CHECK(ChipAfterReading(chips, chips.size() - 1) == std::optional<size_t>(read.size() - 1));
		CHECK(std::none_of(read.begin(), read.end(), [](const PatternChip& chip) { return chip.kind == Kind::Code; }));
		// At the end of the line it stays as it was written.
		CHECK(SameAfterRoundTrip(line));
	}
	CHECK(PatternOfChips(addDate(",/%b")) == ",/'%'b[%date%]");
	CHECK(Shape(ChipsOfPattern(PatternOfChips(addDate("50% off")))) == std::vector<std::string>({ "T:50% off", "F:date" }));
	CHECK(Shape(ChipsOfPattern(PatternOfChips(addDate("$if(%a%,b")))) == std::vector<std::string>({ "T:$if(%a%,b", "F:date" }));

	// Closed code keeps its place as code, and so does unclosed code moved to the end.
	CHECK(PatternOfChips(addDate("$year(%x%) <<")) == "$year(%x%) <<[%date%]");
	std::vector<PatternChip> moved = ChipsOfPattern("%album%[%x%");
	std::vector<PatternChip> first = { FieldChip("date"), moved[1] };
	CHECK(PatternOfChips(first) == "[%date%][%x%");
}

// Text that starts a line with // would turn the line into a comment: its first / goes in quotes.
void TextStartingWithTwoSlashesStaysText() {
	const std::vector<PatternChip> chips = { TextChip("// "), FieldChip("album") };
	const std::string pattern = PatternOfChips(chips);
	CHECK(pattern == "'/'/ [%album%]");
	CHECK(Shape(ChipsOfPattern(pattern)) == Shape(chips));
	CHECK(ChipAfterReading(chips, 1) == std::optional<size_t>(1));
	CHECK(PatternOfChips({ FieldChip("album"), TextChip(" // ") }) == "[%album%] // ");
	// A comment line read as one piece of code stays as it was.
	CHECK(PatternOfChips(ChipsOfPattern("// note")) == "// note");
}

} // namespace

// The red line under a pattern: a lone %, and [ ] that do not pair. Quotes and %fields% hide their brackets.
void APatternsMistakesAreFound() {
	CHECK(ProblemOfPattern("") == PatternProblem::None);
	CHECK(ProblemOfPattern("[%album%] - [%date%]") == PatternProblem::None);
	CHECK(ProblemOfPattern("$if(%date%,[%date%],'['none']')") == PatternProblem::None);
	CHECK(ProblemOfPattern("[%album]") == PatternProblem::UnpairedPercent);
	CHECK(ProblemOfPattern("%album") == PatternProblem::UnpairedPercent);
	CHECK(ProblemOfPattern("[%album%] [Disc %discnumber]") == PatternProblem::UnpairedPercent);
	CHECK(ProblemOfPattern("[%album%") == PatternProblem::MissingCloseBracket);
	CHECK(ProblemOfPattern("[%album% - ") == PatternProblem::MissingCloseBracket);
	CHECK(ProblemOfPattern("%album%]") == PatternProblem::MissingOpenBracket);
	CHECK(ProblemOfPattern("'50%' off") == PatternProblem::None);
	CHECK(ProblemOfPattern("'[' %album%") == PatternProblem::None);
}

// An edit box of one line drops a chip's line breaks. The chip counts as changed only when the rest differs.
void ALineBreakIsNoChange() {
	CHECK(OneLine("a\r\nb\nc\r") == "abc");
	CHECK(OneLine(" a b ") == " a b ");
	const std::vector<PatternChip> chips = ChipsOfPattern("%artist%\r\n%title%");
	CHECK(chips.size() == 3 && OneLine(chips[1].text).empty());
}

// Joined into one line, "// title" above "%title%" would be "// title%title%", a comment that shows nothing.
void CommentLinesAreLeftOutOfALinesPattern() {
	CHECK(OneLinePattern("// title\r\n%title%") == "%title%");
	CHECK(OneLinePattern("%artist%\r\n// title\r\n%title%") == "%artist%%title%");
	CHECK(OneLinePattern("%title%\r\n// the end") == "%title%");
	CHECK(OneLinePattern("%artist%\r\n \t// title\r\n%title%") == "%artist%%title%");
	CHECK(OneLinePattern("// one\n%artist%\n// two\n%title%\n") == "%artist%%title%");
	CHECK(OneLinePattern("// one\r\n// two") == "");
	CHECK(OneLinePattern("// don't\r\n%artist%\r\n// title\r\n%title%") == "%artist%%title%");

	CHECK(OneLinePattern("") == "");
	CHECK(OneLinePattern("// %title%") == "// %title%");
	CHECK(OneLinePattern("$if(%date%,\r\n  %date%,\r\n\r\n  none)") == "$if(%date%,  %date%,  none)");
	CHECK(OneLinePattern("%artist% // %title%\r\n%album%") == "%artist% // %title%%album%");
	CHECK(OneLinePattern("%artist%'\r\n// '%title%") == "%artist%'// '%title%");
}

void RunPatternChipsTests() {
	APatternsMistakesAreFound();
	FieldsAndTextBecomeChips();
	QuotedTextIsText();
	TheRestIsCode();
	EveryLineComesBackTheSame();
	ChangedChipsAreWrittenPlainly();
	TheSelectionFollowsAJoinedTextChip();
	TextStartingWithTwoSlashesStaysText();
	AChipAfterAnOpenQuoteStaysAChip();
	AChipAfterUnclosedCodeStaysAChip();
	ALineBreakIsNoChange();
	CommentLinesAreLeftOutOfALinesPattern();
}
