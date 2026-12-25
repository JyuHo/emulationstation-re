#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiOnlineKey.h"
#include "online/OnlineNextKey.h"
#include "versus/VersusServer.h"
#include "versus/VersusWait.h"

// For a key that was stolen: the player keeps everything but their friend code

void GuiOnlineKey::askToReplace()
{
	const std::string question = _("You keep your ranking, with a new key and a new friend code. The old key will not work anymore. Continue?");
	mWindow->pushGui(new GuiMsgBox(mWindow, question, _("YES"), [this]
	    { replaceKey(); }, _("NO"), nullptr, GuiMsgBoxIcon::ICON_WARNING));
}

void GuiOnlineKey::replaceKey()
{
	const std::string next = OnlineNextKey::of(mKey);
	const auto ask = [key = mKey, next](IGuiLoadingHandler*)
	{
		std::string error;
		VersusServer::replace(key, next, error);
		return error;
	};
	VersusWait::cancel();   // it still has the old key
	mWindow->pushGui(new GuiLoading<std::string>(mWindow, _("PLEASE WAIT"), ask, [this, next](const std::string& error)
	    {
		    Window* window = mWindow;
		    if (!error.empty())
		    {
			    window->pushGui(new GuiMsgBox(window, error, _("OK")));
			    return;
		    }
		    OnlineNextKey::use(next);
		    const auto changed = mChanged;
		    leave();
		    // the same page, with the new key
		    window->pushGui(new GuiOnlineKey(window, changed));
		    window->pushGui(new GuiMsgBox(window, _("Here is your new key. Write it down, and type it on your other computers."), _("OK"))); }));
}
