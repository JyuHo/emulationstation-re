#include "guis/GuiOnlineVersus.h"

#include <algorithm>

// Without any game, joining with a code is still possible
GuiOnlineVersus::GuiOnlineVersus(Window* window, bool isCoop)
    : OnlinePage(window), mIsCoop(isCoop), mAll(load(isCoop)), mGames(mAll), mFilter(genres(mAll)), mIsInActions(mAll.empty())
{
}

void GuiOnlineVersus::update(int deltaTime)
{
	OnlinePage::update(deltaTime);
	mPlayers.update(deltaTime);
}

// The games are on three columns, and the actions are on their right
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

// The actions are left first
void GuiOnlineVersus::back()
{
	if (mIsInActions && !mGames.empty())
		mIsInActions = false;
	else
		OnlinePage::back();
}
