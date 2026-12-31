#include "guis/GuiRommSettings.h"
#include "romm/RommUrl.h"

#include "guis/GuiMsgBox.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemConf.h"
#include "es_rust_romm_pages.h"
#include "es_rust_ui_finish.h"
#include "utils/StringUtil.h"
#include "Window.h"

#include "romm/RommConfig.h"

using namespace Romm;

// The same server written differently (a trailing slash...), or a device not paired yet: the address
// is saved as is. Another server for a paired device needs a confirmation first.
void GuiRommSettings::editServerAddress(const std::string& title, const std::string& value, const std::function<void(std::string)>& save)
{
	Window* window = mWindow;

	auto onEdited = [this, window, save](const std::string& newValue)
	{
		RommConfig config = RommConfig::load();
		if (!es_romm_server_change_needs_confirm(config.isPaired(), normalizeUrl(newValue) == config.pairedUrl))
		{
			save(newValue);
			return;
		}

		const std::string previousUrl = config.pairedUrl;
		window->pushGui(new GuiMsgBox(window, _("CHANGE THE ROMM SERVER?") + "\n" + Utils::String::format(_("This device will be unpaired from %s and its library removed from the game lists. Downloaded games and saves are kept.").c_str(), previousUrl.c_str()), _("CHANGE AND PAIR"), [this, save, newValue, previousUrl]
		    {
			    save(newValue);
			    switchServer(previousUrl); }, _("CANCEL"), nullptr));
	};

	const std::string current = SystemConf::getInstance()->get(CONF_URL);
	const std::string& shown = current.empty() ? value : current;
	const EsTextEditorKind editor = es_text_editor_kind(false, false, Settings::getInstance()->getBool("UseOSK"));
	if (editor == EsTextEditorKind::OnScreenKeyboard)
		window->pushGui(new GuiTextEditPopupKeyboard(window, title, shown, onEdited, false));
	else
		window->pushGui(new GuiTextEditPopup(window, title, shown, onEdited, false));
}
