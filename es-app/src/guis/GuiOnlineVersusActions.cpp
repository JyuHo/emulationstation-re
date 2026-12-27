#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiOnlineVersus.h"
#include "guis/GuiVersus.h"
#include "online/OnlineKeyboard.h"
#include "versus/VersusQuickMatch.h"
#include "versus/VersusWait.h"

// What the player can do with the chosen game
namespace
{
	void askCode(Window* window)
	{
		// the keyboard closes first
		OnlineKeyboard::ask(window, _("CODE OF YOUR FRIEND"), "", [window](const std::string& typed)
		    { window->postToUiThread([window, typed]
			      { GuiVersusJoin::show(window, typed); }); });
	}
}   // namespace

std::vector<GuiOnlineVersus::Action> GuiOnlineVersus::actions() const
{
	std::vector<Action> list;
	Window* window = mWindow;
	if (!mGames.empty())
	{
		const Game& game = mGames[mGame];
		if (game.files.isRight())
			addSearches(list, game);
		else
			list.push_back({ _("WHAT IS MISSING?"), _("What to do to play this game"), [window, text = game.files.advice()]
			    { window->pushGui(new GuiMsgBox(window, text, _("OK"), nullptr, GuiMsgBoxIcon::ICON_INFORMATION)); } });
		// a friend can have the same version
		if (game.files.isRight() || game.files.isDifferent())
			list.push_back({ _("PLAY WITH A FRIEND"), _("Gives you a code to share"), [window, game]
			    { GuiVersusHost::show(window, game.versus, game.file); } });
	}
	list.push_back({ _("JOIN WITH A CODE"), _("Your friend gave you one"), [window]
	    { askCode(window); } });
	return list;
}

void GuiOnlineVersus::addSearches(std::vector<Action>& list, const Game& game) const
{
	Window* window = mWindow;
	list.push_back({ _("QUICK MATCH"), _("A player with a good connection to you"), [window, game]
	    { VersusQuickMatch::start(window, game.versus, game.file); } });
	if (VersusWait::isRunning(*game.versus))
		list.push_back({ _("STOP WAITING"), _("ES looks for a player in the background."), []
		    { VersusWait::cancel(); } });
	else
		list.push_back({ _("WAIT IN THE BACKGROUND"), _("ES tells you when there is a player."), [window, game]
		    {
			    VersusWait::start(window, game.versus, game.file);
			    window->displayNotificationMessage(_("ES looks for a player in the background.")); } });
}
