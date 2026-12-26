#include "guis/GuiRommSettings.h"
#include "romm/RommUrl.h"

#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "LocaleES.h"
#include "Window.h"

#include "romm/RommAuth.h"
#include "romm/RommConfig.h"

using namespace Romm;

// Probe the configured server without pairing. The result reports the version
// and whether the server can pair this device directly.
void GuiRommSettings::testConnection()
{
	const RommConfig config = RommConfig::load();
	if (config.baseUrl().empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ENTER THE SERVER ADDRESS FIRST.")));
		return;
	}

	// The probe runs off the UI thread; its result box is pushed back on the UI
	// thread through the loading callback.
	Window* window = mWindow;
	window->pushGui(new GuiLoading<ServerInfo>(window, _("CONTACTING THE SERVER..."), [config](IGuiLoadingHandler*)
	    { return probeServer(config.baseUrl(), config.allowSelfSigned); }, [window](const ServerInfo& info)
	    {
			if (!info.reachable)
			{
				window->pushGui(new GuiMsgBox(window, _("UNABLE TO REACH THE ROMM SERVER") + "\n" + info.error,
					_("OK"), nullptr, ICON_ERROR));
				return;
			}

			std::string message = _("ROMM SERVER REACHABLE") + "\n" +
				_("VERSION") + ": " + (info.version.empty() ? _("UNKNOWN") : info.version);

			message += '\n';
			message += info.supportsDevicePairing
				? _("DEVICE PAIRING IS AVAILABLE")
				: _("USE A PAIRING CODE CREATED IN THE ROMM WEB INTERFACE");

			window->pushGui(new GuiMsgBox(window, message)); }));
}

void GuiRommSettings::unpair()
{
	Window* window = mWindow;

	window->pushGui(new GuiMsgBox(window, _("UNPAIR THIS DEVICE FROM ROMM?"), _("YES"), [this]
	    {
			RommConfig::clearCredentials(true);
			reopen(); }, _("NO"), nullptr));
}
