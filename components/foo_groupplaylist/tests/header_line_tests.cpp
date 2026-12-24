#include "check.h"
#include "view/header_line.h"

namespace {

constexpr int kEdge = 8;
constexpr int kGap = 12;

// "000…" is 30 wide: a cut summary narrower than that is left out.
constexpr int kShortest = 30;

HeaderLineWidths Widths(int text, int summary) {
	return { text, summary, kShortest };
}

// A header line from 6 to 990 in a window 1000 wide, with "2 tracks · 0:08" 90 wide at its right end.
void TheSummarySitsAtTheRightEndAndTheTextStopsBeforeIt() {
	const HeaderLineSpans spans = SplitHeaderLine({ 6, 990 }, 1000, Widths(300, 90), kEdge, kGap);
	CHECK(spans.summary.right == 990);
	CHECK(spans.summary.left == 900);
	CHECK(spans.text.left == 6);
	CHECK(spans.text.right == 888);
	CHECK(!spans.summaryCut);
}

// The right end is drawn whole.
void ALongTitleIsCutBeforeAShortSummary() {
	const HeaderLineSpans spans = SplitHeaderLine({ 6, 990 }, 1000, Widths(2000, 90), kEdge, kGap);
	CHECK(spans.summary.left == 900 && spans.summary.right == 990);
	CHECK(spans.text.right == 888);
	CHECK(!spans.summaryCut);
}

// In a narrow panel the title takes what it needs, and the right end what is left, cut with "…".
void AShortTitleKeepsItsWidthBeforeALongSummary() {
	const HeaderLineSpans spans = SplitHeaderLine({ 6, 306 }, 1000, Widths(100, 400), kEdge, kGap);
	CHECK(spans.text.left == 6 && spans.text.right == 106);
	CHECK(spans.summary.left == 118 && spans.summary.right == 306);
	CHECK(spans.summaryCut);
}

// Both long: the title gets half the line, the right end the rest after the gap.
void ALongTitleTakesHalfTheLineBeforeALongSummary() {
	const HeaderLineSpans spans = SplitHeaderLine({ 6, 306 }, 1000, Widths(500, 400), kEdge, kGap);
	CHECK(spans.text.right == 156);
	CHECK(spans.summary.left == 168 && spans.summary.right == 306);
	CHECK(spans.summaryCut);
}

// With less left than a few characters, the right end is left out and the title has the whole line.
void ASummaryWithTooLittleRoomIsLeftOut() {
	const HeaderLineSpans spans = SplitHeaderLine({ 6, 76 }, 1000, Widths(500, 400), kEdge, kGap);
	CHECK(spans.summary.left == spans.summary.right);
	CHECK(spans.text.left == 6 && spans.text.right == 76);
	CHECK(!spans.summaryCut);
}

// A right end narrower than "000…" that is drawn whole stays.
void ANarrowSummaryThatFitsStays() {
	const HeaderLineSpans spans = SplitHeaderLine({ 6, 106 }, 1000, Widths(500, 20), kEdge, kGap);
	CHECK(spans.summary.left == 86 && spans.summary.right == 106);
	CHECK(spans.text.right == 74);
}

// The header spans every column, which can run past the window. The summary stays in sight.
void TheSummaryStaysInsideTheWindow() {
	const HeaderLineSpans spans = SplitHeaderLine({ 6, 1400 }, 1000, Widths(300, 90), kEdge, kGap);
	CHECK(spans.summary.right == 992);
	CHECK(spans.text.right == 902 - kGap);
}

// Past the window, half the line is half of what is in sight.
void PastTheWindowTheTitleTakesHalfOfWhatIsInSight() {
	const HeaderLineSpans spans = SplitHeaderLine({ 6, 1400 }, 306, Widths(500, 400), kEdge, kGap);
	CHECK(spans.summary.right == 298);
	CHECK(spans.text.right == 152);
	CHECK(spans.summary.left == 164);
}

void WithoutASummaryTheTextHasTheWholeLine() {
	const HeaderLineSpans spans = SplitHeaderLine({ 6, 990 }, 1000, Widths(2000, 0), kEdge, kGap);
	CHECK(spans.text.left == 6);
	CHECK(spans.text.right == 990);
	CHECK(spans.summary.left == spans.summary.right);
}

// Such as the second line of a header, which must end with "…" in a narrow window.
void WithoutASummaryTheTextStopsInsideTheWindow() {
	const HeaderLineSpans spans = SplitHeaderLine({ 6, 1400 }, 1000, Widths(2000, 0), kEdge, kGap);
	CHECK(spans.text.left == 6);
	CHECK(spans.text.right == 992);
	CHECK(spans.summary.left == spans.summary.right);
}

// The list control measures a title against the whole header, summary included, so on its own it shows no tooltip for a
// title that ends in "…" before the summary.
void TextCutBeforeTheSummaryIsCutOff() {
	CHECK(TextCutOff(900, SplitHeaderLine({ 6, 990 }, 1000, Widths(900, 90), kEdge, kGap).text, 1000));
	CHECK(!TextCutOff(882, SplitHeaderLine({ 6, 990 }, 1000, Widths(882, 90), kEdge, kGap).text, 1000));
	// The title that keeps its width before a long right end is not cut.
	CHECK(!TextCutOff(100, SplitHeaderLine({ 6, 306 }, 1000, Widths(100, 400), kEdge, kGap).text, 1000));
	CHECK(TextCutOff(500, SplitHeaderLine({ 6, 306 }, 1000, Widths(500, 400), kEdge, kGap).text, 1000));
}

void TextRunningPastTheWindowIsCutOff() {
	CHECK(TextCutOff(1100, SplitHeaderLine({ 6, 1400 }, 1000, Widths(1100, 0), kEdge, kGap).text, 1000));
	CHECK(!TextCutOff(900, SplitHeaderLine({ 6, 1400 }, 1000, Widths(900, 0), kEdge, kGap).text, 1000));
}

// Such a line is as tall as the list control's one header line, with a right end and without. A line made bold at the
// same size may move a pixel or two, in a font whose bold has another text cell.
void LinesOfUnchangedSizeAndBoldKeepTheirHeight() {
	const int plain = 20;
	for (const bool end : { true, false }) {
		const std::vector<int> heights = HeaderLineHeights({ { plain, end }, { plain, end } }, plain, 4);
		CHECK(heights.size() == 2u && heights[0] == 24 && heights[1] == 24);
		CHECK(HeaderLinesHeight(heights) == 48);
	}
}

// A larger or smaller second line leaves the plain first line, and what is centred in it, where it was.
void APlainFirstLineIsTheSameAboveALineOfAnotherSize() {
	CHECK(HeaderLineHeights({ { 20, true }, { 32 } }, 20, 4)[0] == 24);
	CHECK(HeaderLineHeights({ { 20, true }, { 16 } }, 20, 4)[0] == 24);
}

// A large line is as tall as its own text needs, the right end or not.
void ALargeLineIsAsTallAsItsText() {
	CHECK(HeaderLineHeights({ { 27, true } }, 20, 4)[0] == 31);
	CHECK(HeaderLineHeights({ { 27, false } }, 20, 4)[0] == 31);
}

// A small line stays tall enough for its right end, whichever line it is; without the end, it is as small as its font.
void ASmallLineMakesRoomForTheRightEnd() {
	CHECK((HeaderLineHeights({ { 16, true }, { 16, false } }, 20, 4) == std::vector<int>{ 24, 20 }));
	CHECK((HeaderLineHeights({ { 16, false }, { 16, true }, { 27, true } }, 20, 4) == std::vector<int>{ 20, 24, 31 }));
}

void TheLineUnderThePointerFollowsTheHeights() {
	const std::vector<int> heights = { 31, 20 };
	CHECK(HeaderLineAt(heights, -5) == 0u);
	CHECK(HeaderLineAt(heights, 30) == 0u);
	CHECK(HeaderLineAt(heights, 31) == 1u);
	CHECK(HeaderLineAt(heights, 100) == 1u);
}

} // namespace

void RunHeaderLineTests() {
	LinesOfUnchangedSizeAndBoldKeepTheirHeight();
	APlainFirstLineIsTheSameAboveALineOfAnotherSize();
	ALargeLineIsAsTallAsItsText();
	ASmallLineMakesRoomForTheRightEnd();
	TheLineUnderThePointerFollowsTheHeights();
	TheSummarySitsAtTheRightEndAndTheTextStopsBeforeIt();
	ALongTitleIsCutBeforeAShortSummary();
	AShortTitleKeepsItsWidthBeforeALongSummary();
	ALongTitleTakesHalfTheLineBeforeALongSummary();
	ASummaryWithTooLittleRoomIsLeftOut();
	ANarrowSummaryThatFitsStays();
	TheSummaryStaysInsideTheWindow();
	PastTheWindowTheTitleTakesHalfOfWhatIsInSight();
	WithoutASummaryTheTextHasTheWholeLine();
	WithoutASummaryTheTextStopsInsideTheWindow();
	TextCutBeforeTheSummaryIsCutOff();
	TextRunningPastTheWindowIsCutOff();
}
