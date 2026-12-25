#include "guis/GuiOnlineVersus.h"

#include "versus/VersusGames.h"

#include <algorithm>

GuiOnlineVersus::GuiOnlineVersus(Window* window, bool isCoop)
    : OnlinePage(window), mIsCoop(isCoop)
{
	for (const auto& versus : VersusGames::load())
	{
		if (versus->isCoop != isCoop)
			continue;
		FileData* file = VersusGames::findGame(*versus);
		mGames.push_back({ versus, file, VersusFiles::check(*versus, file) });
	}
	// the ones that can be played come first
	std::ranges::stable_partition(mGames, [](const Game& game)
	    { return game.files.isRight(); });
	mIsInActions = mGames.empty();
}

void GuiOnlineVersus::update(int deltaTime)
{
	OnlinePage::update(deltaTime);
	mPlayers.update(deltaTime);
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
