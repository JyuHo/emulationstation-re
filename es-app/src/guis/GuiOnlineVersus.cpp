#include "guis/GuiOnlineVersus.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiVersus.h"
#include "online/OnlineKeyboard.h"
#include "versus/VersusGames.h"
#include "versus/VersusQuickMatch.h"
#include "versus/VersusWait.h"

#include <algorithm>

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

GuiOnlineVersus::GuiOnlineVersus(Window* window, bool isCoop)
    : OnlinePage(window), mIsCoop(isCoop)
{
	for (const auto& versus : VersusGames::load())
		if (versus->isCoop == isCoop)
			mGames.push_back({ versus, VersusGames::findGame(*versus) });
	// the ones that can be played come first
	std::ranges::stable_partition(mGames, [](const Game& game)
	    { return game.file != nullptr; });
	mIsInActions = mGames.empty();
}

void GuiOnlineVersus::update(int deltaTime)
{
	OnlinePage::update(deltaTime);
	mPlayers.update(deltaTime);
}

std::vector<GuiOnlineVersus::Action> GuiOnlineVersus::actions() const
{
	std::vector<Action> list;
	Window* window = mWindow;
	if (!mGames.empty() && mGames[mGame].file != nullptr)
	{
		const Game& game = mGames[mGame];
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
		list.push_back({ _("PLAY WITH A FRIEND"), _("Gives you a code to share"), [window, game]
		    { GuiVersusHost::show(window, game.versus, game.file); } });
	}
	list.push_back({ _("JOIN WITH A CODE"), _("Your friend gave you one"), [window]
	    { askCode(window); } });
	return list;
}

void GuiOnlineVersus::move(int x, int y)
{
	constexpr int columns = 3;
	const auto last = static_cast<int>(mGames.size()) - 1;
	const auto place = static_cast<int>(mGame);
	if (mIsInActions)
	{
		mAction = static_cast<size_t>(std::clamp(static_cast<int>(mAction) + y, 0, static_cast<int>(actions().size()) - 1));
		mIsInActions = x >= 0 || mGames.empty();
	}
	else if (x > 0 && (place % columns == columns - 1 || place == last))
	{
		mIsInActions = true;
		mAction = 0;
	}
	else
	{
		const int next = place + x + y * columns;
		const bool leaves = (x < 0 && place % columns == 0) || next < 0 || next > last;
		if (!leaves)
			mGame = static_cast<size_t>(next);
	}
}

void GuiOnlineVersus::choose()
{
	if (!mIsInActions)
	{
		mIsInActions = true;
		mAction = 0;
		return;
	}
	const auto list = actions();
	list[std::min(mAction, list.size() - 1)].run();
}

void GuiOnlineVersus::back()
{
	if (mIsInActions && !mGames.empty())
		mIsInActions = false;
	else
		OnlinePage::back();
}
