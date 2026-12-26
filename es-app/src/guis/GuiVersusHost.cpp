#include "es_rust.h"
#include "guis/GuiVersus.h"

#include "FileData.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/OptionListComponent.h"
#include "components/TextComponent.h"
#include "guis/GuiLoading.h"
#include "guis/GuiNetPlaySettings.h"
#include "versus/VersusFlycast.h"
#include "versus/VersusGames.h"
#include "versus/VersusProgram.h"
#include "versus/VersusRelays.h"

namespace
{
	// On the internet, the relay comes first
	void start(Window* window, FileData* game, const std::shared_ptr<VersusMatch>& match)
	{
		if (!match->announce)
		{
			GuiVersus::play(window, game, match);
			return;
		}
		window->pushGui(new GuiLoading<std::string>(window, _("PLEASE WAIT"), [match](IGuiLoadingHandler*)
		    {
			    std::string error;
			    if (const auto relay = VersusRelays::findChosen(error))
				    match->relay = *relay;
			    return error; }, [window, game, match](const std::string& error)
		    {
			    if (error.empty())
				    GuiVersus::play(window, game, match);
			    else
				    GuiVersus::showError(window, error); }));
	}
}   // namespace

void GuiVersusHost::show(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game)
{
	using Prints = std::optional<EsVersusPrints>;
	window->pushGui(new GuiLoading<Prints>(window, _("PLEASE WAIT"), [versus, game](IGuiLoadingHandler*) -> Prints
	    {
		    EsVersusPrints prints{};
		    if (!VersusGames::readPrints(*versus, game, prints))
			    return std::nullopt;
		    return prints; }, [window, versus, game](const Prints& prints)
	    {
		    const auto code = VersusCode::create();
		    if (!prints || !code)
		    {
			    GuiVersus::showError(window, VersusProgram::notInstalled(*versus));
			    return;
		    }
		    auto match = std::make_shared<VersusMatch>();
		    match->versus = versus;
		    match->nickname = VersusGames::hostName(*code, *prints);
		    match->password = code->password;
		    window->pushGui(new GuiVersusHost(window, match, code->text, game)); }));
}

GuiVersusHost::GuiVersusHost(Window* window, const std::shared_ptr<const VersusMatch>& match, const std::string& code, FileData* game)
    : GuiSettings(window, code)
{
	setSubTitle(match->versus->name + "\n" + _("Give this code to your friend, then start the game."));

	if (match->versus->isFlycast)
	{
		addWithDescription(_("START"), _("Player 1. The match goes through the server of ES-RE: nobody sees your IP address. The settings of the emulator are locked for both players."), nullptr, [this, match, game, code]
		    { VersusFlycast::waitForFriend(mWindow, match->versus, game, code); });
		return;
	}

	auto network = std::make_shared<OptionListComponent<bool>>(mWindow, _("WHERE IS YOUR FRIEND?"), false);
	network->add(_("ON THE INTERNET"), true, true);
	network->add(_("ON THE SAME NETWORK"), false, false);

	addWithDescription(_("START"), _("Player 1. The settings of the emulator are locked for both players."), nullptr, [this, match, game, network]
	    {
		    auto chosen = std::make_shared<VersusMatch>(*match);
		    chosen->announce = network->getSelected();
		    start(mWindow, game, chosen); });

	addWithDescription(_("WHERE IS YOUR FRIEND?"), _("On the internet, the public list of RetroArch shows your IP address and the name of the game while you play."), network);

	const bool hasRelay = !SystemConf::getInstance()->get("global.netplay.relay").empty();
	addWithDescription(_("RELAY"), _("If your friend cannot join, choose a relay near you. It is only used on the internet."),
	    std::make_shared<TextComponent>(mWindow, hasRelay ? _("YES") : _("NO"), ThemeData::getMenuTheme()->Text.font, ThemeData::getMenuTheme()->Text.color), [this]
	    { mWindow->pushGui(new GuiNetPlaySettings(mWindow, 1)); });
}
