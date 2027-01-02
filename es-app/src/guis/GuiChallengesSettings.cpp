#include "guis/GuiChallengesSettings.h"

#include "LocaleES.h"
#include "SystemConf.h"
#include "Window.h"
#include "challenges/Challenges.h"
#include "es_rust_challenge_app.h"
#include "guis/GuiMsgBox.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

GuiChallengesSettings::GuiChallengesSettings(Window* window)
    : GuiSettings(window, _("CHALLENGES SETTINGS"))
{
	addGroup(_("SERVER"));
	addInputTextConfigRow(_("SERVER ADDRESS"), Challenges::CONF_URL, false);
	addInputTextConfigRow(_("PLAYER NAME"), Challenges::CONF_PLAYER, false);
	addInputTextConfigRow(_("ACCESS KEY"), Challenges::CONF_TOKEN, true);

	addSaveFunc([window]
	    {
		    const std::string url = SystemConf::getInstance()->get(Challenges::CONF_URL);
		    std::string address;
		    es_challenges_normalize_url(Utils::RustText::view(url), &address, Utils::RustText::append);
		    if (!Utils::String::trim(url).empty() && address.empty())
			    window->pushGui(new GuiMsgBox(window, _("The address of the server must start with https:// or http://"), _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR)); });
}
