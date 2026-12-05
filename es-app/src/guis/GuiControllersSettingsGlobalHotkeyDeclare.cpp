#include "GuiControllersSettings.h"

#include "ApiSystem.h"
#include "GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "LocaleES.h"

void GuiControllersSettings::declareGlobalHotkey(Window* window, GuiSettings* s)
{
	window->pushGui(new GuiLoading<int>(window, _("YOU'VE 4 SECONDS TO PRESS EXACTLY 2 TIMES THE GLOBAL HOTKEY"), [](auto gui)
	    {
			std::vector<GlobalHotkey> res = ApiSystem::getInstance()->detectGlobalHotkeys();
			if (res.size() == 1)
				ApiSystem::getInstance()->setGlobalHotkey(res[0].device_config, res[0].key, "none");

			return res.size(); }, [this, window, s](int ret)
	    {
			if (ret == 1)
				initializeGlobalHotkeys(window, s);
			else
			{
				if (ret == 0)
					window->pushGui(new GuiMsgBox(window, _("NO GLOBAL HOTKEY DETECTED")));
				else if (ret > 1)
					window->pushGui(new GuiMsgBox(window, _("MORE THAN ONE GLOBAL HOTKEY DETECTED")));
			} }));
}
