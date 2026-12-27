#include "guis/GuiOnline.h"

#include "LocaleES.h"
#include "Window.h"
#include "guis/GuiOnlineChallenges.h"
#include "guis/GuiOnlineVersus.h"

// What there is in ES-ONLINE: the name of each panel, its picture and the page that it opens
void GuiOnline::addPanels()
{
	mPanels.push_back({ _("VERSUS"), _("One against one, fights and races"), OnlineColor::RED, [](OnlineCanvas& canvas, const OnlineArea& area)
	    {
		    canvas.sprite(":/online/punk.png", { area.x, area.y, area.w * 0.48F, area.h });
		    canvas.sprite(":/online/robot.png", { area.x + area.w * 0.52F, area.y, area.w * 0.48F, area.h }, true); },
	    [this]
	    { mWindow->pushGui(new GuiOnlineVersus(mWindow, false)); } });
	mPanels.push_back({ _("CO-OP"), _("Two players, on the same side"), OnlineColor::TEAL, [](OnlineCanvas& canvas, const OnlineArea& area)
	    {
		    canvas.sprite(":/online/knight.png", { area.x, area.y, area.w * 0.55F, area.h });
		    canvas.sprite(":/online/cat.png", { area.x + area.w * 0.45F, area.y, area.w * 0.55F, area.h }); },
	    [this]
	    { mWindow->pushGui(new GuiOnlineVersus(mWindow, true)); } });
	mPanels.push_back({ _("CHALLENGES"), _("One credit, the best score"), OnlineColor::AMBER, [](OnlineCanvas& canvas, const OnlineArea& area)
	    { canvas.sprite(":/online/trophy.png", area.inside(area.w * 0.08F), false, 0x4A3A1CFF); },
	    [this]
	    { GuiOnlineChallenges::show(mWindow); } });
	mPanels.push_back({ _("PROFILE"), _("Your name and your avatar"), OnlineColor::BLUE, [](OnlineCanvas& canvas, const OnlineArea& area)
	    {
		    const auto profile = OnlineProfile::load();
		    canvas.sprite(profile ? profile->avatarFile() : ":/online/ninja.png", area); },
	    [this]
	    { openProfile(); } });
}
