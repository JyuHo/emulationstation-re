#include "es_rust.h"
#include "guis/GuiVersus.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "versus/VersusFiles.h"
#include "versus/VersusFlycast.h"
#include "versus/VersusGames.h"
#include "versus/VersusLobby.h"
#include "versus/VersusProgram.h"

namespace
{
	struct Search
	{
		std::string error;
		std::shared_ptr<VersusMatch> match;
		FileData* game = nullptr;
		std::string question;   // when the files are not the same
	};

	// Everything that can be wrong is said here, rather than by RetroArch once the game runs
	Search search(const VersusCode& code)
	{
		Search result;
		const auto room = VersusLobby::findRoom(code, result.error);
		if (!room)
		{
			result.match = VersusFlycast::joinFriend(code, result.game, result.error);
			return result;
		}

		const auto versus = VersusGames::find(*room, result.game);
		EsVersusPrints prints{};
		const VersusFiles files = versus != nullptr ? VersusFiles::check(*versus, result.game) : VersusFiles();
		if (versus == nullptr)
			result.error = _("This version of ES does not know the game of this match:") + " " + room->game;
		else if (!files.isRight() && !files.isDifferent())
			result.error = versus->name + "\n" + files.advice();
		else if (!VersusGames::readPrints(*versus, result.game, prints))
			result.error = VersusProgram::notInstalled(*versus);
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
		// the files of an arcade game can be put together in several ways: it may work
		if (prints.game != room->prints.game)
			result.question = (files.isRight() ? _("Your friend's file of this game is not the same as yours, which is right.") : files.advice()) + "\n" +
			    _("The match may stop working. Join anyway?");
		return result;
	}
}   // namespace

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
		    if (found.question.empty())
			    play();
		    else
			    window->pushGui(new GuiMsgBox(window, found.question,
			        _("YES"), play, _("NO"), nullptr, GuiMsgBoxIcon::ICON_WARNING)); }));
}
