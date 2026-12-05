#include "guis/GuiRommSettings.h"
#include "guis/GuiRommSettingsText.h"

#include "components/TextComponent.h"
#include "LocaleES.h"
#include "ThemeData.h"

#include "romm/RommConfig.h"

using namespace Romm;

void GuiRommSettings::setupAccount()
{
	RommConfig config = RommConfig::load();
	const auto& theme = ThemeData::getMenuTheme();

	addGroup(_("ACCOUNT"));

	mStatus = std::make_shared<TextComponent>(mWindow, rommAccountText(config), theme->Text.font, theme->Text.color);
	addWithLabel(_("STATUS"), mStatus);

	addEntry(_("TEST CONNECTION"), true, [this]
	    { testConnection(); });
	addEntry(_("PAIR THIS DEVICE"), true, [this]
	    { pairDevice(); });
	addEntry(_("ENTER A PAIRING CODE"), true, [this]
	    { enterPairingCode(); });

	if (config.isPaired())
		addEntry(_("UNPAIR THIS DEVICE"), true, [this]
		    { unpair(); });
}
