#include "guis/GuiOnlineVersus.h"

#include "es_rust_online_versus.h"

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
	const auto list = actions();
	const EsOnlineVersusCursor cursor = es_online_versus_move({ mGame, mAction, mIsInActions }, x, y, mGames.size(), list.size());
	mGame = cursor.game;
	mAction = cursor.action;
	mIsInActions = cursor.inActions;
}

void GuiOnlineVersus::choose()
{
	const auto list = actions();
	const EsOnlineVersusChoose choice = es_online_versus_choose({ mGame, mAction, mIsInActions }, list.size());
	mIsInActions = choice.inActions;
	mAction = choice.action;
	if (choice.run)
		list[choice.action].run();
}

// The actions are left first
void GuiOnlineVersus::back()
{
	if (es_online_versus_back_closes(mIsInActions, mGames.size()))
		OnlinePage::back();
	else
		mIsInActions = false;
}
