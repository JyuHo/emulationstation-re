#include "online/OnlinePage.h"

#include "LocaleES.h"

#include <algorithm>

OnlinePage::OnlinePage(Window* window)
    : GuiComponent(window), mProfile(OnlineProfile::load())
{
	setSize(static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()));
}

bool OnlinePage::input(InputConfig* config, Input input)
{
	if (input.value == 0)
		return true;
	// each of them can close the page: nothing comes after
	if (config->isMappedTo(BUTTON_BACK, input))
		back();
	else if (config->isMappedTo(BUTTON_OK, input))
		choose();
	else if (config->isMappedLike("left", input))
		move(-1, 0);
	else if (config->isMappedLike("right", input))
		move(1, 0);
	else if (config->isMappedLike("up", input))
		move(0, -1);
	else if (config->isMappedLike("down", input))
		move(0, 1);
	else
		press(config, input);
	return true;
}

void OnlinePage::readProfile()
{
	mProfile = OnlineProfile::load();
}

bool OnlinePage::press(InputConfig* config, Input input)
{
	return false;
}

void OnlinePage::back()
{
	delete this;
}

void OnlinePage::render(const Transform4x4f& parentTrans)
{
	mZones.clear();
	mCanvas.begin(parentTrans * getTransform());
	mCanvas.fill(mCanvas.screen(), OnlineColor::GROUND);
	draw(mCanvas);
}

void OnlinePage::onClick(const OnlineArea& area, const std::function<void()>& action)
{
	mZones.push_back({ mCanvas.toScreen(area), action });
}

bool OnlinePage::onMouseClick(int button, bool pressed, int x, int y)
{
	if (button != 1 || !pressed)
		return false;
	const auto zone = std::ranges::find_if(mZones, [x, y](Zone& zone)
	    { return zone.place.contains(x, y); });
	if (zone != mZones.end())
	{
		const auto action = zone->action;   // it can close the page
		action();
	}
	return true;
}

std::vector<HelpPrompt> OnlinePage::getHelpPrompts()
{
	return { HelpPrompt(BUTTON_BACK, _("BACK"), [this]
		         { back(); }),
		HelpPrompt(BUTTON_OK, _("SELECT"), [this]
		    { choose(); }) };
}

void OnlinePage::drawHeader(OnlineCanvas& canvas, const std::string& title) const
{
	canvas.text(title, { 80, 40, 1100, 80 }, { 52, OnlineColor::LIGHT, ALIGN_LEFT, true });
	if (mProfile)
		drawPlayer(canvas, *mProfile, 1840);
}

void OnlinePage::drawPlayer(OnlineCanvas& canvas, const OnlineProfile& profile, float right)
{
	const OnlineArea picture = { right - 76, 42, 76, 76 };
	canvas.fill(picture, profile.background());
	canvas.sprite(profile.avatarFile(), { picture.x, picture.y + 4, picture.w, picture.h - 4 });
	canvas.text(profile.name, { right - 500, 40, 404, 44 }, { 34, OnlineColor::LIGHT, ALIGN_RIGHT, true });
	canvas.text(profile.friendCode, { right - 500, 82, 404, 36 }, { 26, OnlineColor::LIGHT, ALIGN_RIGHT });
}

void OnlinePage::drawAction(OnlineCanvas& canvas, const OnlineArea& area, const std::string& name, const std::string& details, bool isChosen)
{
	canvas.card(area, isChosen ? OnlineColor::AMBER : OnlineColor::BUTTON, 14);
	const unsigned int color = isChosen ? OnlineColor::GROUND : OnlineColor::LIGHT;
	const float left = area.x + 26;
	const float width = area.w - 52;
	canvas.text(name, { left, area.y + 12, width, 46 }, { 34, color, ALIGN_LEFT, true });
	canvas.text(details, { left, area.y + 56, width, 38 }, { 27, isChosen ? OnlineColor::GROUND : OnlineColor::GREY });
}
