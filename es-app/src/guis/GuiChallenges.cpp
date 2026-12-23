#include "guis/GuiChallenges.h"

#include "LocaleES.h"
#include "SystemConf.h"
#include "Window.h"
#include "challenges/ChallengeServer.h"
#include "components/TextComponent.h"
#include "guis/GuiChallenge.h"
#include "guis/GuiChallengeText.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "utils/StringUtil.h"

#include <optional>

void GuiChallenges::show(Window* window)
{
	if (!Challenges::hasServer())
	{
		window->pushGui(new GuiChallenges(window, Challenges::load()));
		return;
	}

	window->pushGui(new GuiLoading<Challenges::List>(window, _("PLEASE WAIT"), [](IGuiLoadingHandler*)
	    { return Challenges::load(); }, [window](const Challenges::List& list)
	    { window->pushGui(new GuiChallenges(window, list)); }));
}

GuiChallenges::GuiChallenges(Window* window, const Challenges::List& list)
    : GuiSettings(window, _("CHALLENGES"))
{
	if (!list.error.empty())
		setSubTitle(_("The server does not answer") + ": " + list.error);
	else if (list.challenges.empty())
		setSubTitle(_("There is no challenge. Put definitions in this folder, or choose a server in the game settings:") + "\n" + Challenges::folder());

	std::optional<Challenge::State> group;
	for (const auto& challenge : list.challenges)
	{
		int64_t days = 0;
		const Challenge::State state = challenge->state(days);
		if (group != state)
		{
			group = state;
			const std::string title = state == Challenge::State::Running ? _("IN PROGRESS") : (state == Challenge::State::Coming ? _("COMING SOON") : _("OVER"));
			mMenu.addGroup(title, true);   // even if the theme hides the groups
		}

		const auto best = GuiChallengeText::bestRun(*challenge);
		addWithDescription(challenge->name, GuiChallengeText::describe(*challenge),
		    GuiChallengeText::makeText(mWindow, best ? std::to_string(best->score) : ""), [this, challenge]
		    { GuiChallenge::show(mWindow, challenge); });
	}
}

GuiChallengesSettings::GuiChallengesSettings(Window* window)
    : GuiSettings(window, _("CHALLENGES SETTINGS"))
{
	addSwitch(_("SHOW CHALLENGES IN MAIN MENU"), "ChallengesMenuitem", true);

	addGroup(_("SERVER"));
	addInputTextConfigRow(_("SERVER ADDRESS"), Challenges::CONF_URL, false);
	addInputTextConfigRow(_("PLAYER NAME"), Challenges::CONF_PLAYER, false);
	addInputTextConfigRow(_("ACCESS KEY"), Challenges::CONF_TOKEN, true);

	addSaveFunc([window]
	    {
		    const std::string url = SystemConf::getInstance()->get(Challenges::CONF_URL);
		    if (!Utils::String::trim(url).empty() && ChallengeServer::normalizeUrl(url).empty())
			    window->pushGui(new GuiMsgBox(window, _("The address of the server must start with https:// or http://"), _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR)); });
}
