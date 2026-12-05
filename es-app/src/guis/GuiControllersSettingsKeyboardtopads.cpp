#include "GuiControllersSettings.h"

#include "ApiSystem.h"
#include "guis/GuiKeyboardtopads.h"
#include "LocaleES.h"

void GuiControllersSettings::openKeyboardtopads()
{
	GuiSettings* s = new GuiSettings(mWindow, _("KEYBOARDTOPADS"), true);

	std::vector<Keyboardtopad> keyboardtopads = ApiSystem::getInstance()->getKeyboardtopads();

	if (keyboardtopads.size() == 0)
		s->addEntry(_("NO DEVICE FOUND (JAMMASD, IPAC...)"), false);
	else
	{
		for (unsigned int i = 0; i < keyboardtopads.size(); i++)
			s->addEntry(keyboardtopads[i].name, false, [this, keyboardtopads, i]
			    { mWindow->pushGui(new GuiKeyboardtopads(mWindow, keyboardtopads[i])); });
	}

	mWindow->pushGui(s);
}
