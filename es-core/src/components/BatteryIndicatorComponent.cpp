// Battery and network indicator of the status bar. It extends the controller
// activity component with the battery and network artwork, choosing one of the
// in-charge, full, 75, 50, 25 and empty icons from the level reported by the
// battery watcher. The icons come from the theme when it defines them and from
// the built-in resource set otherwise; the network badge is only added when its
// SVG is available. On a small screen the component uses the compact position
// and size so it still fits next to the clock and the controller indicators,
// and the status bar re-applies the layout when the theme changes. A missing
// battery hides the whole component until the watcher reports one.

#include "components/BatteryIndicatorComponent.h"

#include "es_rust_core_components_b.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"
#include "ThemeData.h"
#include "InputManager.h"
#include "Settings.h"
#include <SDL3/SDL_power.h>
#include "utils/StringUtil.h"

BatteryIndicatorComponent::BatteryIndicatorComponent(Window* window) : ControllerActivityComponent(window) { }

void BatteryIndicatorComponent::init()
{
	ControllerActivityComponent::init();

	mHorizontalAlignment = ALIGN_RIGHT;

	const float screen[2] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
	const EsBatteryIndicatorPlace place = es_battery_indicator_place(screen, Renderer::ScreenSettings::isSmallScreen());
	setPosition(place.position[0], place.position[1]);
	setSize(place.size[0], place.size[1]);

	mView = ActivityView::BATTERY;

	if (ResourceManager::getInstance()->fileExists(":/battery/incharge.svg"))
		mIncharge = ResourceManager::getInstance()->getResourcePath(":/battery/incharge.svg");

	if (ResourceManager::getInstance()->fileExists(":/battery/full.svg"))
		mFull = ResourceManager::getInstance()->getResourcePath(":/battery/full.svg");

	if (ResourceManager::getInstance()->fileExists(":/battery/75.svg"))
		mAt75 = ResourceManager::getInstance()->getResourcePath(":/battery/75.svg");

	if (ResourceManager::getInstance()->fileExists(":/battery/50.svg"))
		mAt50 = ResourceManager::getInstance()->getResourcePath(":/battery/50.svg");

	if (ResourceManager::getInstance()->fileExists(":/battery/25.svg"))
		mAt25 = ResourceManager::getInstance()->getResourcePath(":/battery/25.svg");

	if (ResourceManager::getInstance()->fileExists(":/battery/empty.svg"))
		mEmpty = ResourceManager::getInstance()->getResourcePath(":/battery/empty.svg");	

	if (ResourceManager::getInstance()->fileExists(":/network.svg"))
	{
		mView |= ActivityView::NETWORK;
		mNetworkImage = TextureResource::get(ResourceManager::getInstance()->getResourcePath(":/network.svg"), false, true);
	}

	updateBatteryInfo();
}
