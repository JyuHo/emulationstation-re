#include "guis/GuiGamelistOptions.h"

#include "LocaleES.h"
#include "es_rust_ui_more.h"

bool GuiGamelistOptions::input(InputConfig* config, Input input)
{
	if (es_list_options_input(config->isMappedTo(BUTTON_BACK, input) || config->isMappedTo("select", input), input.value != 0))
	{
		delete this;
		return true;
	}

	return mMenu.input(config, input);
}

HelpStyle GuiGamelistOptions::getHelpStyle()
{
	HelpStyle style = HelpStyle();
	style.applyTheme(mSystem->getTheme(), "system");
	return style;
}

std::vector<HelpPrompt> GuiGamelistOptions::getHelpPrompts()
{
	auto prompts = mMenu.getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("CLOSE"), [this]
	    { delete this; }));
	return prompts;
}

bool GuiGamelistOptions::onMouseClick(int button, bool pressed, int x, int y)
{
	if (pressed && button == 1 && !mMenu.isMouseOver())
	{
		delete this;
		return true;
	}

	return (button == 1);
}
