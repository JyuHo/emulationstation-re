#include "es_rust.h"
#include "guis/GuiVersus.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Window.h"
#include "es_rust_ui_more.h"
#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "utils/RustText.h"
#include "versus/VersusAgreement.h"
#include "versus/VersusGames.h"
#include "versus/VersusJoin.h"
#include "versus/VersusProgress.h"

#include <chrono>

namespace
{
	VersusJoin join(const VersusRoom& room, const VersusCode& code)
	{
		FileData* game = nullptr;
		const auto versus = VersusGames::find(room, game);
		if (versus == nullptr)
			return { nullptr, nullptr, _("This version of ES does not know the game of this match:") + " " + room.game, "" };
		VersusJoin found = VersusJoin::check(*versus, game, room.prints);
		if (!found.error.empty())
			return found;

		found.match = std::make_shared<VersusMatch>();
		found.match->versus = versus;
		found.match->nickname = VersusGames::playerName();
		found.match->password = code.password;
		found.match->room = room;
		if (found.match->openBridge())
			return found;
		return { nullptr, nullptr, _("THE MATCH CANNOT START."), "" };
	}

	// On the internet, the host waits on the server
	VersusJoin findFar(const VersusCode& code)
	{
		constexpr auto patience = std::chrono::seconds(5);

		const VersusProgress progress = { []
			{ return false; }, [](const std::string&) {} };
		VersusJoin found = VersusAgreement::join(code, patience, progress);
		if (es_versus_join_needs_no_match_error(found.match != nullptr, !found.error.empty()))
			found.error = _("There is no match with this code. Your friend must start the game first, then wait a few seconds.");
		return found;
	}

	VersusJoin search(const VersusCode& code)
	{
		const auto room = VersusRoom::findNear(code);
		return room ? join(*room, code) : findFar(code);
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

	window->pushGui(new GuiLoading<VersusJoin>(window, _("LOOKING FOR THE MATCH"), [code](IGuiLoadingHandler*)
	    { return search(*code); }, [window](const VersusJoin& found)
	    {
		    if (found.match == nullptr)
		    {
			    GuiVersus::showError(window, found.error);
			    return;
		    }
		    const auto play = [window, found]
		    {
			    VersusAgreement::accept(*found.match);
			    GuiVersus::play(window, found.game, found.match); };
		    if (!es_versus_join_asks_question(Utils::RustText::view(found.question)))
			    play();
		    else
			    window->pushGui(new GuiMsgBox(window, found.question,
			        _("YES"), play, _("NO"), nullptr, GuiMsgBoxIcon::ICON_WARNING)); }));
}
