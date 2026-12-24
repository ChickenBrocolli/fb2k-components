#include "check.h"

#include "controls/press_state.h"

namespace {

constexpr int kOk = 1;
constexpr int kCancel = 2;

void AButtonLooksPressedFromThePress() {
	PressState<int> press;
	CHECK(!press.LooksPressed(kOk, kOk));
	press.Press(kOk);
	CHECK(press.LooksPressed(kOk, kOk));
	CHECK(!press.LooksPressed(kCancel, kOk));
}

// Off the button with the press held, it looks as without a press; back on it, pressed again.
void LeavingWithThePressHeldUndoesTheLook() {
	PressState<int> press;
	press.Press(kOk);
	CHECK(!press.LooksPressed(kOk, std::nullopt));
	CHECK(!press.LooksPressed(kOk, kCancel));
	CHECK(!press.LooksPressed(kCancel, kCancel));
	CHECK(press.LooksPressed(kOk, kOk));
}

void TheReleaseEndsThePress() {
	PressState<int> press;
	press.Press(kOk);
	press.End();
	CHECK(!press.LooksPressed(kOk, kOk));
	CHECK(!press.Pressed());
}

void APressOnNothingPressesNothing() {
	PressState<int> press;
	press.Press(std::nullopt);
	CHECK(!press.LooksPressed(kOk, kOk));
}

// A press on a row's tick, let go on the × of the row below, must not remove that row.
void OnlyAReleaseOnThePressedButtonIsAClick() {
	PressState<int> press;
	press.Press(kOk);
	CHECK(press.Release(kOk));
	CHECK(!press.Pressed());
	press.Press(kOk);
	CHECK(!press.Release(kCancel));
	press.Press(kOk);
	CHECK(!press.Release(std::nullopt));
	press.Press(std::nullopt);
	CHECK(!press.Release(kOk));
	press.Press(std::nullopt);
	CHECK(!press.Release(std::nullopt));
	// One press is one click.
	press.Press(kOk);
	CHECK(press.Release(kOk) && !press.Release(kOk));
}

} // namespace

void RunPressStateTests() {
	OnlyAReleaseOnThePressedButtonIsAClick();
	AButtonLooksPressedFromThePress();
	LeavingWithThePressHeldUndoesTheLook();
	TheReleaseEndsThePress();
	APressOnNothingPressesNothing();
}
