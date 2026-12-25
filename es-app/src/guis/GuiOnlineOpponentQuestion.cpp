#include "guis/GuiOnlineOpponent.h"

#include "LocaleES.h"
#include "utils/StringUtil.h"
#include "versus/VersusGames.h"

// How the question looks: the names, the connection, the time that is left and the two buttons
namespace
{
	std::string connection(int ping)
	{
		if (ping <= 40)
			return _("very good connection");
		return ping <= 80 ? _("good connection") : _("average connection");
	}
}   // namespace

void GuiOnlineOpponent::drawQuestion(OnlineCanvas& canvas)
{
	const VersusOpponent& opponent = mSearch->opponent();
	const std::string name = VersusGames::playerName();
	canvas.text(name, { 120, 810, 520, 100 }, { 70, OnlineColor::LIGHT, ALIGN_CENTER, true });
	canvas.text(opponent.name, { 1280, 810, 520, 100 }, { 70, OnlineColor::LIGHT, ALIGN_CENTER, true });
	canvas.text(std::to_string(opponent.ping) + " ms, " + connection(opponent.ping), { 1280, 910, 520, 46 }, { 30, OnlineColor::GREY, ALIGN_CENTER });

	const int left = PATIENCE - mTime;
	const int seconds = (left + 999) / 1000;
	canvas.text(mSearch->versus()->name, { 660, 800, 600, 46 }, { 34, OnlineColor::LIGHT, ALIGN_CENTER });
	canvas.text(Utils::String::format(ngettext("%i second to answer", "%i seconds to answer", seconds), seconds), { 660, 846, 600, 40 }, { 28, OnlineColor::GREY, ALIGN_CENTER });
	canvas.fill({ 720, 894, 480, 12 }, OnlineColor::BUTTON);
	canvas.fill({ 720, 894, 480 * static_cast<float>(left) / static_cast<float>(PATIENCE), 12 }, OnlineColor::AMBER);

	const OnlineArea play = { 700, 924, 250, 76 };
	const OnlineArea refuse = { 970, 924, 250, 76 };
	canvas.card(play, mWillPlay ? OnlineColor::AMBER : OnlineColor::BUTTON, 14);
	canvas.card(refuse, mWillPlay ? OnlineColor::BUTTON : OnlineColor::AMBER, 14);
	canvas.text(_("PLAY"), play.inside(12), { 36, mWillPlay ? OnlineColor::GROUND : OnlineColor::LIGHT, ALIGN_CENTER, true });
	canvas.text(_("REFUSE"), refuse.inside(12), { 36, mWillPlay ? OnlineColor::LIGHT : OnlineColor::GROUND, ALIGN_CENTER, true });
	onClick(play, [this]
	    { accept(); });
	onClick(refuse, [this]
	    { back(); });
}
