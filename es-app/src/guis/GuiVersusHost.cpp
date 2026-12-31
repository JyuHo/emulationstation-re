// The page of the player who creates a match against a friend: it makes the code of the match, shows it, then
// starts the game or waits for the friend.
#include "es_rust.h"
#include "guis/GuiVersus.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Window.h"
#include "components/OptionListComponent.h"
#include "es_rust_ui_more.h"
#include "guis/GuiLoading.h"
#include "versus/VersusGames.h"
#include "versus/VersusMeeting.h"
#include "versus/VersusProgram.h"

void GuiVersusHost::show(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game)
{
	// The prints of the game and of the emulator say whether both players have the same ones. To read the files can
	// take a few seconds, so it is done behind a window that waits.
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
		    // the name of the host has the prints: the other ES compares them with its own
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

	// Flycast only plays through the server. RetroArch can also play straight between two computers of
	// the same network, so the page offers the choice of where the friend is; the rules that decide
	// these cases and when the host waits for the server are in Rust.
	if (!es_versus_host_needs_network_choice(match->versus->isFlycast))
	{
		addWithDescription(_("START"), _("Player 1. The match goes through the server of ES-RE: nobody sees your IP address. The settings of the emulator are locked for both players."), nullptr, [this, match, game, code]
		    { VersusMeeting::waitForFriend(mWindow, match->versus, game, code); });
		return;
	}

	// RetroArch can also play straight between two computers of the same network
	auto network = std::make_shared<OptionListComponent<bool>>(mWindow, _("WHERE IS YOUR FRIEND?"), false);
	network->add(_("ON THE INTERNET"), true, true);
	network->add(_("ON THE SAME NETWORK"), false, false);

	addWithDescription(_("START"), _("Player 1. The settings of the emulator are locked for both players."), nullptr, [this, match, game, code, network]
	    {
		    if (es_versus_host_waits(false, network->getSelected()))
			    VersusMeeting::waitForFriend(mWindow, match->versus, game, code);
		    else
			    GuiVersus::play(mWindow, game, match); });

	addWithDescription(_("WHERE IS YOUR FRIEND?"), _("On the internet, the match goes through the server of ES-RE: nobody sees your IP address."), network);
}
