#include "check.h"

#include <string>
#include <vector>

#include "groups/cover_line_looks.h"

namespace {

using L = CoverLineLook;
using Looks = std::vector<std::vector<L>>;

void OneCoverIsNeverDimmed() {
	CHECK((CoverLineLooks({ { "Bach", "1999" } }) == Looks{ { L::Normal, L::Normal } }));
}

// Each cover is compared with the one directly above it, not with the first.
void ALineLikeTheCoverAboveIsDimmed() {
	const Looks looks = CoverLineLooks({ { "Bach", "FLAC" }, { "Bach", "MP3" }, { "Mozart", "MP3" } });
	CHECK((looks == Looks{ { L::Normal, L::Normal }, { L::Dimmed, L::Normal }, { L::Normal, L::Dimmed } }));
}

void AValueThatComesBackAfterAnotherIsNotDimmed() {
	const Looks looks = CoverLineLooks({ { "FLAC" }, { "MP3" }, { "FLAC" } });
	CHECK((looks == Looks{ { L::Normal }, { L::Normal }, { L::Normal } }));
}

// A cover with fewer lines reads the missing ones as empty, and every cover gets a look for every line.
void AMissingLineReadsAsEmpty() {
	const Looks looks = CoverLineLooks({ { "A", "" }, { "A" }, { "A", "x" } });
	CHECK((looks == Looks{ { L::Normal, L::Normal }, { L::Dimmed, L::Dimmed }, { L::Dimmed, L::Normal } }));
}

void ALinePastTheEndLooksNormal() {
	CHECK(LookOfLine({ L::Dimmed }, 0) == L::Dimmed);
	CHECK(LookOfLine({ L::Dimmed }, 1) == L::Normal);
	CHECK(CoverLineLooks({}).empty());
}

} // namespace

void RunCoverLineLooksTests() {
	OneCoverIsNeverDimmed();
	ALineLikeTheCoverAboveIsDimmed();
	AValueThatComesBackAfterAnotherIsNotDimmed();
	AMissingLineReadsAsEmpty();
	ALinePastTheEndLooksNormal();
}
