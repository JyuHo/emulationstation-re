#include "guis/GuiRommSettings.h"

#include "LocaleES.h"
#include "Window.h"
#include "es_rust.h"
#include "guis/SettingsRow.h"
#include "romm/RommPlaySessions.h"
#include "utils/RustText.h"
#include "views/ViewController.h"

using namespace Romm;

GuiRommSettings::GuiRommSettings(Window* window)
    : GuiSettings(window, _("ROMM"))
{
	const RommConfig config = RommConfig::load();
	const EsText scopes = Utils::RustText::view(config.scopes);

	SettingsPartLinks links;
	links.open = [this](EsRowAction action)
	{ openRow(action); };
	links.has = [isPaired = config.isPaired()](const EsSettingsNeed& need)
	{ return need.kind == EsSettingsNeedKind::Paired && isPaired; };
	links.about[CONF_PLAYSESSIONS] = settingsRowText(es_romm_about_play_time(scopes, RommPlaySessions::missingPermission()));
	links.about[CONF_SYNCSAVES] = settingsRowText(es_romm_about_saves(scopes));
	addPart(EsSettingsPart::Romm, links);

	addSaveFunc([this]
	    {
		if (getVariable("reloadGames"))
			mWindow->postToUiThread([window = mWindow] { ViewController::reloadAllGames(window, false); }); });
}

void GuiRommSettings::reopen()
{
	replaceWith([window = mWindow]
	    { window->pushGui(new GuiRommSettings(window)); });
}
