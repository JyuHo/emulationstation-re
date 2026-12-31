#include "guis/GuiGameOptions.h"

#include "LocaleES.h"
#include "es_rust_ui_more.h"
#include "guis/GuiMenu.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

// Back or select closes the panel; X opens the advanced game options directly
// when the system exposes them.
bool GuiGameOptions::input(InputConfig* config, Input input)
{
	const EsOptionsInput action = es_game_options_input(config->isMappedTo(BUTTON_BACK, input) || config->isMappedTo("select", input), input.value != 0,
	    config->isMappedTo("x", input), mHasAdvancedGameOptions);
	if (action == EsOptionsInput::Close)
	{
		close();
		return true;
	}

	if (action == EsOptionsInput::Advanced)
	{
		GuiMenu::popGameConfigurationGui(mWindow, mGame);
		close();
		return true;
	}

	return mMenu.input(config, input);
}

HelpStyle GuiGameOptions::getHelpStyle()
{
	HelpStyle style = HelpStyle();
	style.applyTheme(mSystem->getTheme(), "system");
	return style;
}

// The help row mirrors the same two shortcuts as input().
std::vector<HelpPrompt> GuiGameOptions::getHelpPrompts()
{
	auto prompts = mMenu.getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("CLOSE"), [this]
	    { close(); }));

	if (mHasAdvancedGameOptions)
	{
		prompts.push_back(HelpPrompt("x", _("ADVANCED GAME OPTIONS"), [this]
		    {
			GuiMenu::popGameConfigurationGui(mWindow, mGame);
			close(); }));
	}

	return prompts;
}

IGameListView* GuiGameOptions::getGamelist()
{
	return ViewController::get()->getGameListView(mSystem).get();
}

void GuiGameOptions::close()
{
	delete this;
}

// The panel is a fake fullscreen overlay: it always receives the click so a
// click outside the menu can close it.
bool GuiGameOptions::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	if (pResult)
		pResult->push_back(this);

	GuiComponent::hitTest(x, y, parentTransform, pResult);
	return true;
}

bool GuiGameOptions::onMouseClick(int button, bool pressed, int x, int y)
{
	if (pressed && button == 1 && !mMenu.isMouseOver())
	{
		close();
		return true;
	}

	return (button == 1);
}
