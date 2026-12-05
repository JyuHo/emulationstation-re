#include "guis/GuiRommSettings.h"
#include "romm/RommUrl.h"

#include "guis/GuiMenu.h"
#include "guis/GuiMsgBox.h"
#include "components/SwitchComponent.h"
#include "components/TextComponent.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "views/ViewController.h"

#include "guis/GuiRommSettingsText.h"
#include "romm/RommConfig.h"
#include "romm/RommPlaySessions.h"
#include "romm/RommSaves.h"
#include "romm/RommSync.h"

using namespace Romm;

// The integration switch is saved by GuiSettings; the finalize callback uses it
// to rebuild the main menu when the RomM entry must appear or disappear.
void GuiRommSettings::setupIntegration()
{
	addGroup(_("INTEGRATION"));

	mEnabled = addSwitch(_("ENABLE ROMM INTEGRATION"),
	    _("Show RomM in the main menu and use the server as a game source."),
	    CONF_ENABLED, false, [this]
	    { mNeedsMenuReload = true; });
}

// Changing the server invalidates the token issued by the previous one, so the
// address callback unpairs the device when needed.
void GuiRommSettings::setupServer()
{
	RommConfig config = RommConfig::load();

	addGroup(_("SERVER"));

	addInputTextRow(_("SERVER ADDRESS"), config.url, false, nullptr, [this](const std::string& value)
	    {
		bool wasPaired = RommConfig::load().isPaired();

		SystemConf::getInstance()->set(CONF_URL, normalizeUrl(value));
		SystemConf::getInstance()->saveSystemConf();

		// A token belongs to the server that issued it: changing the address unpairs.
		RommConfig after = RommConfig::load();
		if (!after.token.empty() && !after.isPaired())
		{
			RommConfig::clearCredentials(true);
			if (wasPaired)
				mWindow->displayNotificationMessage(_("ROMM SERVER CHANGED; THIS DEVICE IS NOW UNPAIRED"));
		}

		if (mStatus != nullptr)
		{
			mStatus->setText(rommAccountText(RommConfig::load()));
			mMenu.updateSize();
		} });

	mInsecure = addSwitch(_("ALLOW SELF-SIGNED CERTIFICATE"),
	    _("Only for HTTPS servers using a certificate you created yourself."),
	    CONF_INSECURE, false, nullptr);
}

// Account status and the actions that pair, test or remove the device.
