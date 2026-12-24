#include "guis/GuiVersus.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Settings.h"
#include "Window.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "versus/VersusGames.h"
#include "versus/VersusLobby.h"

namespace
{
	struct Search
	{
		std::string error;
		std::shared_ptr<VersusMatch> match;
		FileData* game = nullptr;
		bool isSameGame = false;
	};

	// Everything that can be wrong is said here, rather than by RetroArch once the game runs
	Search search(const VersusCode& code)
	{
		Search result;
		const auto room = VersusLobby::findRoom(code, result.error);
		if (!room)
			return result;

		const auto versus = VersusGames::find(room->game, result.game);
		EsVersusPrints prints{};
		if (versus == nullptr)
			result.error = _("This version of ES does not know the game of this match:") + " " + room->game;
		else if (result.game == nullptr)
			result.error = _("YOU DO NOT HAVE THIS GAME") + ": " + versus->name + " (" + room->game + ")";
		else if (!VersusGames::readPrints(*versus, result.game, prints))
			result.error = _("THIS CORE IS NOT INSTALLED:") + " " + versus->core;
		else if (prints.core != room->prints.core)
			result.error = _("You do not have the same version of the core as your friend. Update it on both computers:") + " " + versus->core;
		if (!result.error.empty())
			return result;

		result.match = std::make_shared<VersusMatch>();
		result.match->versus = versus;
		result.match->nickname = VersusGames::playerName();
		result.match->password = code.password;
		result.match->room = room;
		if (!result.match->openBridge())
		{
			result.error = _("THE MATCH CANNOT START.");
			result.match = nullptr;
			return result;
		}
		result.isSameGame = prints.game == room->prints.game;
		return result;
	}
}   // namespace

void GuiVersusJoin::ask(Window* window)
{
	const auto join = [window](const std::string& typed)
	{ window->postToUiThread([window, typed]
		  { show(window, typed); }); };
	const std::string title = _("CODE OF YOUR FRIEND");
	if (Settings::getInstance()->getBool("UseOSK"))
		window->pushGui(new GuiTextEditPopupKeyboard(window, title, "", join, false));
	else
		window->pushGui(new GuiTextEditPopup(window, title, "", join, false));
}

void GuiVersusJoin::show(Window* window, const std::string& typed)
{
	const auto code = VersusCode::read(typed);
	if (!code)
	{
		GuiVersus::showError(window, _("This is not a code. It has 8 letters or digits, like 7K3F-9QMT."));
		return;
	}

	window->pushGui(new GuiLoading<Search>(window, _("LOOKING FOR THE MATCH"), [code](IGuiLoadingHandler*)
	    { return search(*code); }, [window](const Search& found)
	    {
		    if (found.match == nullptr)
		    {
			    GuiVersus::showError(window, found.error);
			    return;
		    }
		    const auto play = [window, found]
		    { GuiVersus::play(window, found.game, found.match); };
		    if (found.isSameGame)
			    play();
		    else   // the files of an arcade game can be put together in several ways: it may work
			    window->pushGui(new GuiMsgBox(window, _("Your file of this game is not the same as your friend's. The match may stop working. Join anyway?"),
			        _("YES"), play, _("NO"), nullptr, GuiMsgBoxIcon::ICON_WARNING)); }));
}
