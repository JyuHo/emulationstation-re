// Input and per-frame update of the simple game list view: the short presses open the game, search
// or options, the long presses open the game options or the save states, and the letter jumps and
// system switching follow the quick navigation settings.
#include "views/gamelist/ISimpleGameListView.h"

#include "Settings.h"
#include "views/UIModeController.h"
#include "SystemData.h"

#include <string>
#include <utility>
#include "watchers/NetworkStateWatcher.h"

namespace
{
	EsGameListKeys pressedKeys(InputConfig* config, Input input, const std::string& next, const std::string& previous)
	{
		const auto is = [&](const std::string& name)
		{ return config->isMappedTo(name, input); };
		return {
			.isButton = is(BUTTON_OK) || is("x") || is("y") || is("select"),
			.isReleased = input.value == 0,
			.l3 = is("l3"),
			.back = is(BUTTON_BACK),
			.next = config->isMappedLike(next, input),
			.previous = config->isMappedLike(previous, input),
			.l2 = config->isMappedLike("l2", input),
			.r2 = config->isMappedLike("r2", input)
		};
	}
}   // namespace

// A new IP address refreshes the {global.ip} bindings of the theme
void ISimpleGameListView::OnWatcherChanged(IWatcher* component)
{
	if (dynamic_cast<NetworkStateWatcher*>(component) != nullptr)
		mNetworkBindingsDirty = true;
}

void ISimpleGameListView::update(const int deltaTime)
{
	// watcher notifications arrive on a worker thread: refresh the theme here
	if (mNetworkBindingsDirty.exchange(false))
		updateThemeExtrasBindings();

	GuiComponent::update(deltaTime);

	const std::pair<MultiStateInput*, EsGameListButton> buttons[] = {
		{ &mOKButton, EsGameListButton::Ok },
		{ &mSelectButton, EsGameListButton::Select },
		{ &mYButton, EsGameListButton::Y },
		{ &mXButton, EsGameListButton::X }
	};
	for (const auto& [button, name] : buttons)
	{
		if (!button->isLongPressed(deltaTime))
			continue;

		const EsGameListState state = actionState();
		run(es_game_list_held(&state, name));
		return;
	}
}

bool ISimpleGameListView::input(InputConfig* config, Input input)
{
	const EsGameListState state = actionState();
	const auto isPressed = [&](MultiStateInput& button, EsGameListButton name)
	{ return button.isShortPressed(config, input) && run(es_game_list_pressed(&state, name)); };
	if (isPressed(mOKButton, EsGameListButton::Ok) || isPressed(mYButton, EsGameListButton::Y) || isPressed(mXButton, EsGameListButton::X))
		return true;
	if (!state.isKid && isPressed(mSelectButton, EsGameListButton::Select))
		return true;

	const EsGameListKeys keys = pressedKeys(config, input, getQuickSystemSelectRightButton(), getQuickSystemSelectLeftButton());
	return run(es_game_list_moved(&state, &keys)) || IGameListView::input(config, input);
}

EsGameListState ISimpleGameListView::actionState()
{
	const auto settings = Settings::getInstance();
	SystemData* system = mRoot->getSystem();
	return {
		.optionsAtNorth = settings->getBool("GameOptionsAtNorth"),
		.quickSystem = settings->getBool("QuickSystemSelect"),
		.quickLetter = settings->getBool("QuickJumpLetter"),
		.isKid = UIModeController::getInstance()->isUIModeKid(),
		.hasSaves = cursorHasSaveStatesEnabled(),
		.isOfGames = system->isGameSystem() || system->isGroupSystem(),
		.isPopup = mPopup.list != nullptr
	};
}
