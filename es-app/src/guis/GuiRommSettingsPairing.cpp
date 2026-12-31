#include "guis/GuiRommSettings.h"
#include "romm/RommUrl.h"

#include "guis/GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiRommPairing.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "guis/RommPageText.h"
#include "LocaleES.h"
#include "Settings.h"
#include "Window.h"
#include "es_rust_romm_pages.h"
#include "es_rust_ui_finish.h"
#include "utils/RustText.h"

#include "romm/RommAuth.h"
#include "romm/RommConfig.h"
#include "romm/RommSync.h"

using namespace Romm;

using Utils::RustText::view;

// Prefer the server's device pairing endpoint. Servers without it fall back to
// a pairing code created in the RomM web interface.
void GuiRommSettings::pairDevice()
{
	const RommConfig config = RommConfig::load();
	if (config.baseUrl().empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ENTER THE SERVER ADDRESS FIRST.")));
		return;
	}

	// Probe first: the pairing screen and the code path need different data.
	Window* window = mWindow;
	std::string url = config.baseUrl();
	bool insecure = config.allowSelfSigned;

	window->pushGui(new GuiLoading<ServerInfo>(window, _("CONTACTING THE SERVER..."), [url, insecure](IGuiLoadingHandler*)
	    { return probeServer(url, insecure); }, [this, window, config](const ServerInfo& info)
	    {
			switch (es_romm_pairing_plan(info.reachable, info.supportsDevicePairing))
			{
			case EsRommPairingPlan::Unreachable:
				window->pushGui(new GuiMsgBox(window, _("UNABLE TO REACH THE ROMM SERVER") + "\n" + info.error,
					_("OK"), nullptr, ICON_ERROR));
				return;
			case EsRommPairingPlan::Code:
				enterPairingCode();
				return;
			case EsRommPairingPlan::Pairing:
				window->pushGui(new GuiRommPairing(window, config, [this](bool paired)
				{
					if (paired)
					{
						RommSync::requestSync(true);
						reopen();
					}
				}));
				return;
			} }));
}

// Exchange a web-generated code in the background. A successful exchange
// starts a library sync and reopens the settings page with the new account.
void GuiRommSettings::enterPairingCode()
{
	const RommConfig config = RommConfig::load();
	if (config.baseUrl().empty())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ENTER THE SERVER ADDRESS FIRST.")));
		return;
	}

	// The code entry uses the on-screen keyboard when it is enabled.
	Window* window = mWindow;
	auto onCode = [this, window, config](const std::string& code)
	{
		window->pushGui(new GuiLoading<std::string>(window, _("PAIRING..."), [config, code](IGuiLoadingHandler*)
		    {
				RommConfig cfg = config;
				std::string error;
				return exchangePairingCode(cfg, code, error) ? std::string() : error; }, [this, window](const std::string& error)
		    {
				if (!error.empty())
				{
				    std::string message;
				    es_romm_pairing_failed(view(error), &message, appendRommText);
				    window->pushGui(new GuiMsgBox(window, message,
				        _("OK"), nullptr, ICON_ERROR));
				    return;
			    }

			    window->displayNotificationMessage(_("PAIRED WITH ROMM"));
			    RommSync::requestSync(true);
			    reopen(); }));
	};

	const EsTextEditorKind editor = es_text_editor_kind(false, false, Settings::getInstance()->getBool("UseOSK"));
	if (editor == EsTextEditorKind::OnScreenKeyboard)
		window->pushGui(new GuiTextEditPopupKeyboard(window, _("ROMM PAIRING CODE"), "", onCode, false));
	else
		window->pushGui(new GuiTextEditPopup(window, _("ROMM PAIRING CODE"), "", onCode, false));
}
