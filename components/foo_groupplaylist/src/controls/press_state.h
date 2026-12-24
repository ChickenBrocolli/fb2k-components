#pragma once

#include <optional>
#include <utility>

// The button a held press began on, for the pressed look of drawn buttons. A button looks pressed from the press while
// the pointer is on it; off it with the press still held, it looks as without a press, and back on it, pressed again, at
// once each time. A release or a lost press ends it, and a release over what the press began on is a click (Release).
// Kept apart from the window so the unit tests build without Windows.
template <typename Hit>
class PressState {
public:
	// A press on hit; nullopt for a press on nothing that acts.
	void Press(std::optional<Hit> hit) { m_pressed = std::move(hit); }
	void End() { m_pressed.reset(); }
	// Ends the press with the pointer over under (nullopt: over nothing that acts). Whether it was a click.
	bool Release(const std::optional<Hit>& under) {
		const bool click = m_pressed && under && *under == *m_pressed;
		End();
		return click;
	}
	const std::optional<Hit>& Pressed() const { return m_pressed; }
	// Whether button looks pressed while the pointer is over under (nullopt: over nothing that acts).
	bool LooksPressed(const Hit& button, const std::optional<Hit>& under) const {
		return m_pressed && *m_pressed == button && under && *under == button;
	}

private:
	std::optional<Hit> m_pressed;
};
