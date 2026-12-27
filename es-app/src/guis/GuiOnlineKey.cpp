#include "guis/GuiOnlineKey.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "online/OnlineKey.h"
#include "online/OnlineKeyboard.h"
#include "versus/VersusServer.h"
#include "versus/VersusWait.h"

#include <algorithm>

GuiOnlineKey::GuiOnlineKey(Window* window, const std::function<void()>& changed)
    : OnlinePage(window), mChanged(changed), mKey(OnlineKey::own())
{
	mActions.push_back({ _("TYPE MY KEY"), _("You already have a profile on another computer"), [this]
	    { typeKey(); } });
	if (!OnlineProfile::load())
		return;
	mActions.push_back({ _("REPLACE MY KEY"), _("Somebody else may know it"), [this]
	    { askToReplace(); } });
	mActions.push_back({ _("DELETE MY PROFILE"), _("From the server and from this computer"), [this]
	    { askToDelete(); } });
}

void GuiOnlineKey::move(int x, int y)
{
	const int last = static_cast<int>(mActions.size()) - 1;
	mCursor = static_cast<size_t>(std::clamp(static_cast<int>(mCursor) + y, 0, last));
}

void GuiOnlineKey::choose()
{
	mActions[mCursor].run();
}

void GuiOnlineKey::typeKey()
{
	OnlineKeyboard::ask(mWindow, _("YOUR KEY"), "", [this](const std::string& typed)
	    { useKey(typed); });
}

void GuiOnlineKey::useKey(const std::string& typed)
{
	const std::string key = OnlineKey::clean(typed);
	if (key.empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("This is not a key. It has 20 letters or digits."), _("OK")));
		return;
	}
	const auto use = [this, key]
	{
		VersusWait::cancel();   // it still has the other key
		OnlineKey::change(key);
		leave();
	};
	if (key == mKey || !OnlineProfile::load())   // nothing to lose
		use();
	else
		mWindow->pushGui(new GuiMsgBox(mWindow, _("The key shown on this page will be replaced. Without a copy of it, its profile is lost. Continue?"), _("YES"), use, _("NO"), nullptr, GuiMsgBoxIcon::ICON_WARNING));
}

void GuiOnlineKey::askToDelete()
{
	mWindow->pushGui(new GuiMsgBox(
	    mWindow, _("Your name, your avatar, your friend code and your key will be deleted. This cannot be undone. Continue?"), _("NO"), nullptr, _("YES"), [this]
	    { deleteProfile(); }, GuiMsgBoxIcon::ICON_WARNING));
}

// First from the server: without the key, nobody could ask for it anymore
void GuiOnlineKey::deleteProfile()
{
	const auto ask = [key = mKey](IGuiLoadingHandler*)
	{
		std::string error;
		VersusServer::forget(key, error);
		return error;
	};
	VersusWait::cancel();   // it would write the player again
	mWindow->pushGui(new GuiLoading<std::string>(mWindow, _("PLEASE WAIT"), ask, [this](const std::string& error)
	    {
		    if (!error.empty())
		    {
			    mWindow->pushGui(new GuiMsgBox(mWindow, error, _("OK")));
			    return;
		    }
		    OnlineProfile::erase();
		    leave(); }));
}

void GuiOnlineKey::leave()
{
	const auto changed = mChanged;
	delete this;
	changed();
}
