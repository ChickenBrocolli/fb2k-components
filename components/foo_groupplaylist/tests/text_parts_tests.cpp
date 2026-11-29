#include "check.h"
#include "text/text_parts.h"

namespace {

void CheckParts(const std::vector<TextPart>& parts, const std::vector<TextPart>& expected) {
	CHECK(parts.size() == expected.size());
	for (size_t index = 0; index < parts.size() && index < expected.size(); ++index) {
		CHECK(parts[index].text == expected[index].text);
		CHECK(parts[index].dim == expected[index].dim);
		CHECK(parts[index].shade == expected[index].shade);
	}
}

void ABracketedPartIsDim() {
	CheckParts(SplitBracketParts("Song (Remastered 2012)"), { { "Song ", false }, { "(Remastered 2012)", true } });
}

void TextAfterTheBracketIsPlainAgain() {
	CheckParts(SplitBracketParts("A [live] B {x}"), { { "A ", false }, { "[live]", true }, { " B ", false }, { "{x}", true } });
}

void NestedBracketsStayInOneDimPart() {
	CheckParts(SplitBracketParts("T (mix (edit)) end"), { { "T ", false }, { "(mix (edit))", true }, { " end", false } });
}

void AnUnclosedBracketDimsTheRest() {
	CheckParts(SplitBracketParts("T (open"), { { "T ", false }, { "(open", true } });
}

void AStrayClosingBracketIsPlain() {
	CheckParts(SplitBracketParts("a) b"), { { "a) b", false } });
}

void TextWithoutBracketsIsOnePlainPart() {
	CheckParts(SplitBracketParts("Plain"), { { "Plain", false } });
	CHECK(SplitBracketParts("").empty());
	CHECK(!HasBracket("Plain"));
	CHECK(HasBracket("x [y]"));
}

// The marks foobar2000 makes of < and > in a pattern (kDimMark, kBrightMark).
const std::string D(1, kDimMark);
const std::string B(1, kBrightMark);

void AMarkShadesTheTextAfterIt() {
	CheckParts(SplitTextParts("a" + D + "dim" + B + "b" + B + "hi" + D, false), { { "a" }, { "dim", false, -1 }, { "b" }, { "hi", false, 1 } });
}

// As the Default UI showed in 2.26: three steps each way, counted further.
void StepsStopAtThreeButKeepCounting() {
	CheckParts(SplitTextParts("a" + D + D + D + D + "x" + B + "y" + B + "z", false), { { "a" }, { "xy", false, -3 }, { "z", false, -2 } });
	CheckParts(SplitTextParts(B + B + B + B + "x" + D + "y", false), { { "xy", false, 3 } });
}

void AnUnclosedMarkShadesTheRest() {
	CheckParts(SplitTextParts("a" + D + "b c", false), { { "a" }, { "b c", false, -1 } });
}

// One counter: a < inside a bright part takes it back to plain.
void MarksAddUp() {
	CheckParts(SplitTextParts("p " + B + "a " + D + "b" + B + " c" + D + " q", false), { { "p " }, { "a ", false, 1 }, { "b" }, { " c", false, 1 }, { " q" } });
}

void BracketsAndMarksTogether() {
	CheckParts(SplitTextParts("T (x" + D + "y) z" + B, true), { { "T " }, { "(x", true }, { "y)", true, -1 }, { " z", false, -1 } });
	CheckParts(SplitTextParts("T (x)", false), { { "T (x)" } });
}

void MarksCanBeTakenOut() {
	CHECK(HasColorMarks("a" + D + "b"));
	CHECK(!HasColorMarks("a <b>"));
	CHECK(WithoutColorMarks(D + "a" + B + B + "b" + D) == "ab");
}

// As the Default UI reads a pattern: only the < and > outside quotes become marks.
void APatternGetsMarksOutsideQuotes() {
	CHECK(WithColorMarks("<%title%> >x<") == D + "%title%" + B + " " + B + "x" + D);
	CHECK(WithColorMarks("'<'a'>' $if(%x%,<y>,'it''s <z>')") == "'<'a'>' $if(%x%," + D + "y" + B + ",'it''s <z>')");
	CHECK(WithColorMarks("plain") == "plain");
	// A comment line keeps its marks and quotes out of the count.
	CHECK(WithColorMarks("// don't <x>\n<a> '<'\n  // it's\n>b<") == "// don't <x>\n" + D + "a" + B + " '<'\n  // it's\n" + B + "b" + D);
	CHECK(WithColorMarks("a // b <c>") == "a // b " + D + "c" + B);
}

} // namespace

void RunTextPartsTests() {
	ABracketedPartIsDim();
	TextAfterTheBracketIsPlainAgain();
	NestedBracketsStayInOneDimPart();
	AnUnclosedBracketDimsTheRest();
	AStrayClosingBracketIsPlain();
	TextWithoutBracketsIsOnePlainPart();
	AMarkShadesTheTextAfterIt();
	StepsStopAtThreeButKeepCounting();
	AnUnclosedMarkShadesTheRest();
	MarksAddUp();
	BracketsAndMarksTogether();
	MarksCanBeTakenOut();
	APatternGetsMarksOutsideQuotes();
}
