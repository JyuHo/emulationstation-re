#include "guis/GuiKeyMappingEditor.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "LocaleES.h"

void GuiKeyMappingEditor::close()
{
	if (!mDirty)
	{
		delete this;
		return;
	}

	mWindow->pushGui(new GuiMsgBox(mWindow, _("SAVE CHANGES?"), _("YES"), [this]
	    { save(); delete this; }, _("NO"), [this]
	    { delete this; }));
}

void GuiKeyMappingEditor::deleteMapping()
{
	mWindow->pushGui(new GuiMsgBox(mWindow, _("ARE YOU SURE?"), _("YES"), [this]
	    { mMapping.deleteFile(); delete this; }, _("NO"), [] {}));
}

void GuiKeyMappingEditor::save()
{
	if (!mDirty)
		return;

	mMapping.save();
	mDirty = false;
}

void GuiKeyMappingEditor::updateHelpPrompts()
{
	if (mWindow->peekGui() != this)
		return;

	std::vector<HelpPrompt> prompts = getHelpPrompts();
	mWindow->setHelpPrompts(prompts, getHelpStyle());
}
