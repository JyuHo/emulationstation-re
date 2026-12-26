#pragma once
#ifndef ES_APP_VIEWS_GAMELIST_LIST_POPUP_H
#define ES_APP_VIEWS_GAMELIST_LIST_POPUP_H

#include <functional>
#include <memory>

class GuiComponent;
class IGameListView;

// A list that is opened over another view, for the games that look like another one. Without a list, it is not one.
struct ListPopup
{
	std::shared_ptr<IGameListView> list;   // itself, so that it lives until it is closed
	std::shared_ptr<GuiComponent> parent;
	std::function<void()> onExit;
};

#endif   // ES_APP_VIEWS_GAMELIST_LIST_POPUP_H
