#include "guis/GuiOnline.h"

#include "LocaleES.h"
#include "Window.h"
#include "es_rust_online_pages.h"
#include "guis/GuiOnlineChallenges.h"
#include "guis/GuiOnlineVersus.h"
#include "guis/SettingsRow.h"

// What there is in ES-ONLINE: the name of each panel, its picture and the page that it opens
void GuiOnline::addPanels()
{
	const EsOnlinePanel versus = es_online_home_panel(0);
	mPanels.push_back({ settingsRowText(versus.name), settingsRowText(versus.details), versus.color, [](OnlineCanvas& canvas, const OnlineArea& area)
	    {
		    canvas.sprite(":/online/punk.png", { area.x, area.y, area.w * 0.48F, area.h });
		    canvas.sprite(":/online/robot.png", { area.x + area.w * 0.52F, area.y, area.w * 0.48F, area.h }, true); },
	    [this]
	    { mWindow->pushGui(new GuiOnlineVersus(mWindow, false)); } });

	const EsOnlinePanel coop = es_online_home_panel(1);
	mPanels.push_back({ settingsRowText(coop.name), settingsRowText(coop.details), coop.color, [](OnlineCanvas& canvas, const OnlineArea& area)
	    {
		    canvas.sprite(":/online/knight.png", { area.x, area.y, area.w * 0.55F, area.h });
		    canvas.sprite(":/online/cat.png", { area.x + area.w * 0.45F, area.y, area.w * 0.55F, area.h }); },
	    [this]
	    { mWindow->pushGui(new GuiOnlineVersus(mWindow, true)); } });

	const EsOnlinePanel challenges = es_online_home_panel(2);
	mPanels.push_back({ settingsRowText(challenges.name), settingsRowText(challenges.details), challenges.color, [](OnlineCanvas& canvas, const OnlineArea& area)
	    { canvas.sprite(":/online/trophy.png", area.inside(area.w * 0.08F), false, 0x4A3A1CFF); },
	    [this]
	    { GuiOnlineChallenges::show(mWindow); } });

	const EsOnlinePanel profile = es_online_home_panel(3);
	mPanels.push_back({ settingsRowText(profile.name), settingsRowText(profile.details), profile.color, [](OnlineCanvas& canvas, const OnlineArea& area)
	    {
		    const auto loaded = OnlineProfile::load();
		    canvas.sprite(loaded ? loaded->avatarFile() : ":/online/ninja.png", area); },
	    [this]
	    { openProfile(); } });
}
