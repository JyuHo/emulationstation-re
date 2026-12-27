#include "guis/GuiMetaDataEd.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "views/ViewController.h"

#include <algorithm>

void GuiMetaDataEd::close(bool closeAllWindows)
{
	// find out if the user made any changes
	const bool dirty = std::any_of(mEditors.cbegin(), mEditors.cend(), [this](const std::shared_ptr<GuiComponent>& editor)
	    { return isChanged(editor->getTag(), valueOf(editor)); });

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
