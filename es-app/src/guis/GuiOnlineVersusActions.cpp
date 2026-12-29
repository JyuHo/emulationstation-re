#include "LocaleES.h"
#include "Window.h"
#include "es_rust_online_versus.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiOnlineVersus.h"
#include "guis/GuiVersus.h"
#include "guis/SettingsRow.h"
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
	struct Context
	{
		Window* window;
		const Game* game;
		std::vector<Action>* list;
	};
	Context context = { mWindow, mGames.empty() ? nullptr : &mGames[mGame], &list };
	const Game* game = context.game;
	es_online_versus_actions(game != nullptr, game && game->files.isRight(), game && game->files.isDifferent(), game && VersusWait::isRunning(*game->versus), &context, [](void* out, const EsOnlineVersusAction* action)
	    {
		    auto& context = *static_cast<Context*>(out);
		    const std::string name = settingsRowText(action->name), details = settingsRowText(action->details);
		    const Game* game = context.game;
		    Window* window = context.window;
		    auto add = [&](auto run) { context.list->push_back({ name, details, run }); };
		    switch (action->kind)
		    {
		    case EsOnlineVersusActionKind::WhatIsMissing:
			    add([window, text = game ? game->files.advice() : std::string()] { window->pushGui(new GuiMsgBox(window, text, _("OK"), nullptr, GuiMsgBoxIcon::ICON_INFORMATION)); });
			    break;
		    case EsOnlineVersusActionKind::QuickMatch:
			    add([window, game = *game] { VersusQuickMatch::start(window, game.versus, game.file); });
			    break;
		    case EsOnlineVersusActionKind::StopWaiting:
			    add([] { VersusWait::cancel(); });
			    break;
		    case EsOnlineVersusActionKind::WaitInBackground:
			    add([window, game = *game] { VersusWait::start(window, game.versus, game.file); window->displayNotificationMessage(_("ES looks for a player in the background.")); });
			    break;
		    case EsOnlineVersusActionKind::PlayWithFriend:
			    add([window, game = *game] { GuiVersusHost::show(window, game.versus, game.file); });
			    break;
		    case EsOnlineVersusActionKind::JoinWithCode:
			    add([window] { askCode(window); });
			    break;
		    } });
	return list;
}
