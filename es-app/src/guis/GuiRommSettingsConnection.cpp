#include "guis/GuiRommSettings.h"
#include "romm/RommUrl.h"

#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/RommPageText.h"
#include "LocaleES.h"
#include "Window.h"
#include "es_rust_romm_pages.h"
#include "utils/RustText.h"

#include "romm/RommAuth.h"
#include "romm/RommConfig.h"

using namespace Romm;

using Utils::RustText::view;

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
			std::string message;
			es_romm_connection_text(info.reachable, view(info.version), info.supportsDevicePairing, view(info.error), &message, appendRommText);
			if (!info.reachable)
				window->pushGui(new GuiMsgBox(window, message, _("OK"), nullptr, ICON_ERROR));
			else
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
