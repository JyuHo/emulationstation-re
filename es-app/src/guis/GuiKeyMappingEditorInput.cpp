#include "guis/GuiKeyMappingEditor.h"
#include "Window.h"
#include "Settings.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "LocaleES.h"
#include "views/ViewController.h"

bool GuiKeyMappingEditor::input(InputConfig* config, Input input)
{
	if (GuiComponent::input(config, input))
		return true;

	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
	{
		close();
		return true;
	}

	if (config->isMappedTo("start", input) && input.value != 0)
	{
		save();

		// close everything
		Window* window = mWindow;
		while (window->peekGui() && window->peekGui() != ViewController::get())
			delete window->peekGui();

		return true;
	}

	const std::string buttons = mList->size() > 0 ? mList->getSelected() : "";
	if (!buttons.empty() && input.value != 0 && config->isMappedTo("y", input))
	{
		editDescription(buttons);
		return true;
	}

	if (!buttons.empty() && input.value != 0 && config->isMappedTo("x", input))
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ARE YOU SURE YOU WANT TO DELETE THIS ITEM?"), _("YES"), [this, buttons]
		    { follow(mMapping.setKeys(mPlayer, buttons, {})); }, _("NO"), nullptr));
		return true;
	}

	if (mTabs->input(config, input))
		return true;

	return false;
}

void GuiKeyMappingEditor::editDescription(const std::string& buttons)
{
	const auto accept = [this, buttons](const std::string& text)
	{ follow(mMapping.setDescription(mPlayer, buttons, text)); };

	const std::string current = mDescriptions[buttons];
	if (Settings::getInstance()->getBool("UseOSK"))
		mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, _("EDIT DESCRIPTION"), current, accept, false));
	else
		mWindow->pushGui(new GuiTextEditPopup(mWindow, _("EDIT DESCRIPTION"), current, accept, false));
}

std::vector<HelpPrompt> GuiKeyMappingEditor::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("SAVE")));

	if (mList->size() > 0 && !mList->getSelected().empty())
	{
		prompts.push_back(HelpPrompt("x", _("DELETE MAPPING")));
		prompts.push_back(HelpPrompt("y", _("EDIT DESCRIPTION")));
	}

	return prompts;
}
