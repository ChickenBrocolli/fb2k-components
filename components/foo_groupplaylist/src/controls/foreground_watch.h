#pragma once

#include <functional>
#include <map>

// Calls changed each time the window in front changes, in any program, while the watch lives. Windows tells of the change
// (EVENT_SYSTEM_FOREGROUND) through the message loop of the thread that made the watch, so changed runs on that thread,
// inside its GetMessage or PeekMessage, which goes on waiting after it.
class ForegroundWatch {
public:
	explicit ForegroundWatch(std::function<void()> changed) : m_changed(std::move(changed)) {
		m_hook = ::SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, Changed, 0, 0, WINEVENT_OUTOFCONTEXT);
		if (m_hook) Watches()[m_hook] = this;
	}
	~ForegroundWatch() {
		if (!m_hook) return;
		Watches().erase(m_hook);
		::UnhookWinEvent(m_hook);
	}
	ForegroundWatch(const ForegroundWatch&) = delete;
	ForegroundWatch& operator=(const ForegroundWatch&) = delete;

private:
	// The hook's callback has no context of its own, so each hook finds its watch here.
	static std::map<HWINEVENTHOOK, ForegroundWatch*>& Watches() {
		static std::map<HWINEVENTHOOK, ForegroundWatch*> watches;
		return watches;
	}
	// A copy is called: changed may end the watch that holds it.
	static void CALLBACK Changed(HWINEVENTHOOK hook, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
		const auto found = Watches().find(hook);
		if (found == Watches().end()) return;
		const std::function<void()> changed = found->second->m_changed;
		changed();
	}

	std::function<void()> m_changed;
	HWINEVENTHOOK m_hook = nullptr;
};
