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

	if (mList->size() > 0 && !mList->getSelected().empty())
	{
		std::string mappingName = mList->getSelected();
		std::string mappingDescription = mMapping.getMappingDescription(mPlayer, mappingName);

		if (config->isMappedTo("y", input) && input.value != 0)
		{
			auto updateVal = [this, mappingName](const std::string& newVal)
			{
				if (mMapping.updateMappingDescription(mPlayer, mappingName, newVal))
				{
					mDirty = true;
					loadList(true);
				}
			};

			if (Settings::getInstance()->getBool("UseOSK"))
				mWindow->pushGui(new GuiTextEditPopupKeyboard(mWindow, _("EDIT DESCRIPTION"), mappingDescription, updateVal, false));
			else
				mWindow->pushGui(new GuiTextEditPopup(mWindow, _("EDIT DESCRIPTION"), mappingDescription, updateVal, false));

			return true;
		}

		if (config->isMappedTo("x", input) && input.value != 0)
		{
			mWindow->pushGui(new GuiMsgBox(mWindow, _("ARE YOU SURE YOU WANT TO DELETE THIS ITEM?"), _("YES"), [this, mappingName]
			    {
				if (mMapping.removeMapping(mPlayer, mappingName))
				{
					mDirty = true;
					loadList(true);
				} }, _("NO"), nullptr));

			return true;
		}
	}

	if (mTabs->input(config, input))
		return true;

	return false;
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
