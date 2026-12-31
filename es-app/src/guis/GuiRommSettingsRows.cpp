// The rows of the RomM page that show a state, and the entries that only start something.
#include "guis/GuiRommSettings.h"

#include "LocaleES.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/TextComponent.h"
#include "es_rust_romm_pages.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiRommSettingsText.h"
#include "guis/RommPageText.h"
#include "romm/RommSaves.h"
#include "romm/RommSync.h"
#include "romm/RommUrl.h"
#include "utils/RustText.h"
#include "views/ViewController.h"

using namespace Romm;

using Utils::RustText::view;

namespace
{
	std::string syncText(const std::string& state)
	{
		std::string text;
		es_romm_sync_text(view(state), &text, appendRommText);
		return text;
	}
}   // namespace

std::string rommAccountText(const RommConfig& config)
{
	std::string text;
	es_romm_account_text(config.isPaired(), view(config.username), &text, appendRommText);
	return text;
}

std::shared_ptr<TextComponent> GuiRommSettings::addState(const std::string& label, const std::string& state)
{
	const auto theme = ThemeData::getMenuTheme();
	auto text = std::make_shared<TextComponent>(mWindow, state, theme->Text.font, theme->Text.color);
	addWithLabel(label, text);
	return text;
}

// Changing the server invalidates the token issued by the previous one: editing the address of a
// paired device asks first, then switchServer() unpairs, drops the old library and pairs again.
void GuiRommSettings::addAddress()
{
	const auto edit = [this](Window*, const std::string& title, const std::string& value, const std::function<void(std::string)>& save)
	{ editServerAddress(title, value, save); };

	addInputTextRow(_("SERVER ADDRESS"), RommConfig::load().url, false, edit, [this](const std::string& value)
	    {
		SystemConf::getInstance()->set(CONF_URL, normalizeUrl(value));
		SystemConf::getInstance()->saveSystemConf();

		// A token belongs to the server that issued it: a token left for another address is dropped.
		const RommConfig after = RommConfig::load();
		const std::string base = after.baseUrl();
		if (es_romm_should_clear_token(view(after.token), view(after.pairedUrl), view(base)))
			RommConfig::clearCredentials(true);

		mAccount->setText(rommAccountText(RommConfig::load()));
		updateSize(); });
}

void GuiRommSettings::addAccount()
{
	mAccount = addState(_("STATUS"), rommAccountText(RommConfig::load()));
}

void GuiRommSettings::addLibraryState()
{
	addState(_("SYNC STATUS"), syncText(RommSync::getStatus()));
}

void GuiRommSettings::addSavesState()
{
	addState(_("SAVE SYNC STATUS"), syncText(RommSaves::getStatus()));
}

void GuiRommSettings::synchronize()
{
	const bool isStarted = RommSync::requestSync(true);
	mWindow->displayNotificationMessage(isStarted ? _("ROMM SYNCHRONIZATION STARTED") : _("ROMM SYNCHRONIZATION ALREADY RUNNING"));
}

// The page writes its switches when it closes
void GuiRommSettings::applyLibrary()
{
	replaceWith([window = mWindow]
	    {
		RommSync::clearPendingChanges();
		ViewController::reloadAllGames(window, false); });
}

void GuiRommSettings::synchronizeSaves()
{
	if (!SystemConf::getInstance()->getBool(CONF_SYNCSAVES, false))
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("ENABLE THE SAVE SYNC FIRST.")));
		return;
	}
	RommSaves::syncAllAsync();
	mWindow->displayNotificationMessage(_("SAVE SYNCHRONIZATION STARTED"));
}
