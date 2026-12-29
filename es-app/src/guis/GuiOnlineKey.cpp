#include "guis/GuiOnlineKey.h"

#include "LocaleES.h"
#include "Window.h"
#include "es_rust_online_pages.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/SettingsRow.h"
#include "online/OnlineKey.h"
#include "online/OnlineKeyboard.h"
#include "utils/RustText.h"
#include "versus/VersusServer.h"
#include "versus/VersusWait.h"

using Utils::RustText::view;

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
	const EsOnlineKeyUse decision = es_online_key_use(view(key), view(mKey), OnlineProfile::load().has_value());
	if (decision == EsOnlineKeyUse::Invalid)
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, settingsRowText(es_online_message(EsOnlineMessage::InvalidKey)), _("OK")));
		return;
	}
	const auto use = [this, key]
	{
		VersusWait::cancel();   // it still has the other key
		OnlineKey::change(key);
		leave();
	};
	if (decision == EsOnlineKeyUse::Use)   // nothing to lose
		use();
	else
		mWindow->pushGui(new GuiMsgBox(mWindow, settingsRowText(es_online_message(EsOnlineMessage::ConfirmUseKey)), _("YES"), use, _("NO"), nullptr, GuiMsgBoxIcon::ICON_WARNING));
}

void GuiOnlineKey::askToDelete()
{
	mWindow->pushGui(new GuiMsgBox(
	    mWindow, settingsRowText(es_online_message(EsOnlineMessage::ConfirmDeleteProfile)), _("NO"), nullptr, _("YES"), [this]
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
