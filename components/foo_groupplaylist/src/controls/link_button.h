#pragma once

#include <helpers/DarkMode.h>
#include <libPPUI/DarkMode-CHyperLink.h>

#include "controls/ui_kit.h"

// "Syntax help" on the Columns page and in the preset editor: libPPUI's link control, which shows the hand and follows
// dark mode. Its own blue for dark mode is a dark one, so there the link takes the accent blue the editor draws with.
class SyntaxLink : public DarkMode::CHyperLinkImpl<SyntaxLink> {
	using Link = DarkMode::CHyperLinkImpl<SyntaxLink>;

public:
	DECLARE_WND_CLASS(L"GroupPlaylistLink")

	BEGIN_MSG_MAP(SyntaxLink)
		MESSAGE_HANDLER(DarkMode::msgSetDarkMode(), OnSetDarkMode)
		CHAIN_MSG_MAP(Link)
	END_MSG_MAP()

private:
	LRESULT OnSetDarkMode(UINT message, WPARAM dark, LPARAM lParam, BOOL&) {
		LRESULT result = 0;
		// The base takes the light colour back by itself.
		Link::ProcessWindowMessage(m_hWnd, message, dark, lParam, result);
		if (dark != 0) {
			m_clrLink = MakeUiPalette(true).accent;
			Invalidate();
		}
		return result;
	}
};

// A click comes to the page as WM_COMMAND with the control's ID.
// Call after the page's texts are translated: the control keeps the text it has when attached.
inline void AttachSyntaxLink(SyntaxLink& link, HWND control, fb2k::CDarkModeHooks& dark) {
	link.SetHyperLinkExtendedStyle(HLINK_COMMANDBUTTON | HLINK_NOTOOLTIP);
	link.SubclassWindow(control);
	dark.AddCtrlMsg(link);
}
