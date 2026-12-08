#include "guis/GuiMetaDataEd.h"

#include "LocaleES.h"
#include "Window.h"
#include "components/OptionListComponent.h"
#include "guis/GuiMsgBox.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

#include <cstdlib>

void GuiMetaDataEd::close(bool closeAllWindows)
{
	// find out if the user made any changes
	bool dirty = false;
	for (unsigned int i = 0; i < mEditors.size(); i++)
	{
		auto ed = mEditors.at(i);
		auto key = ed->getTag();
		auto value = ed->getValue();

		if (key == "core" || key == "emulator")
		{
			std::shared_ptr<OptionListComponent<std::string>> list = std::static_pointer_cast<OptionListComponent<std::string>>(ed);
			value = list->getSelected();
		}

		if (key == "genre")
			continue;

		if (key == "genres" || key == "tags")
		{
			std::shared_ptr<OptionListComponent<std::string>> list = std::static_pointer_cast<OptionListComponent<std::string>>(ed);
			value = Utils::String::join(list->getSelectedObjects(), ",");
		}

		std::string mdv = mMetaData->get(key, false);

		if (key == "rating")
		{
			mdv = std::to_string(Utils::String::toDouble(mdv));
			value = std::to_string(Utils::String::toDouble(value));
		}
		else
			mdv = Utils::String::replace(mdv, "not-a-date-time", "19700101T010000");

		if (mdv != value)
		{
			dirty = true;
			break;
		}
	}

	std::function<void()> closeFunc;
	if (!closeAllWindows)
	{
		closeFunc = [this]
		{ delete this; };
	}
	else
	{
		Window* window = mWindow;
		closeFunc = [window]
		{
			while (window->peekGui() != ViewController::get())
				delete window->peekGui();
		};
	}

	if (dirty)
	{
		// changes were made, ask if the user wants to save them
		mWindow->pushGui(new GuiMsgBox(mWindow, _("SAVE CHANGES?"), _("YES"), [this, closeFunc]
		    { if (save()) closeFunc(); }, _("NO"), closeFunc));
	}
	else
	{
		closeFunc();
	}
}
