#include "components/BatteryIconComponent.h"

#include "Settings.h"
#include "es_rust_status_icons.h"
#include "utils/Platform.h"
#include "utils/RustText.h"
#include "watchers/BatteryLevelWatcher.h"
#include "resources/ResourceManager.h"

namespace
{
	EsBatteryInfo view(const Utils::Platform::BatteryInformation& info)
	{
		return { info.hasBattery, info.level, info.isCharging };
	}

	EsBatteryInfo queryBattery()
	{
		return view(Utils::Platform::queryBatteryInformation());
	}

	void setPath(EsBatteryIcon* state, uint8_t which, const std::string& path)
	{
		es_battery_icon_set_path(state, which, Utils::RustText::view(path));
	}
}   // namespace

BatteryIconComponent::BatteryIconComponent(Window* window)
    : ImageComponent(window), mState(es_battery_icon_new())
{
	setPath(mState, 0, ResourceManager::getInstance()->getResourcePath(":/battery/incharge.svg"));
	setPath(mState, 1, ResourceManager::getInstance()->getResourcePath(":/battery/full.svg"));
	setPath(mState, 2, ResourceManager::getInstance()->getResourcePath(":/battery/75.svg"));
	setPath(mState, 3, ResourceManager::getInstance()->getResourcePath(":/battery/50.svg"));
	setPath(mState, 4, ResourceManager::getInstance()->getResourcePath(":/battery/25.svg"));
	setPath(mState, 5, ResourceManager::getInstance()->getResourcePath(":/battery/empty.svg"));

	WatchersManager::getInstance()->RegisterNotify(this);

	BatteryLevelWatcher* watcher = WatchersManager::GetComponent<BatteryLevelWatcher>();
	if (watcher != nullptr)
		es_battery_icon_set_battery(mState, view(watcher->getBatteryInfo()));
}

BatteryIconComponent::~BatteryIconComponent()
{
	WatchersManager::getInstance()->UnregisterNotify(this);
	es_battery_icon_free(mState);
}

void BatteryIconComponent::OnWatcherChanged(IWatcher* component)
{
	BatteryLevelWatcher* watcher = dynamic_cast<BatteryLevelWatcher*>(component);
	if (watcher != nullptr)
		es_battery_icon_set_battery(mState, view(watcher->getBatteryInfo()));
}

void BatteryIconComponent::update(int deltaTime)
{
	ImageComponent::update(deltaTime);

	EsBatteryIconUpdate update = {};
	std::string picture;
	es_battery_icon_update(mState, Utils::RustText::view(Settings::getInstance()->getString("ShowBattery")), queryBattery, &update, &picture, Utils::RustText::append);
	if (!update.updated)
		return;

	setVisible(update.visible);
	if (update.setsPicture)
		setImage(picture);
}

void BatteryIconComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	ImageComponent::applyTheme(theme, view, element, properties);

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, getThemeTypeName());
	if (!elem)
		return;

	const char* const names[] = { "incharge", "full", "at75", "at50", "at25", "empty" };
	for (int index = 0; index < 6; ++index)
	{
		const std::string name = names[index];
		if (elem->has(name) && ResourceManager::getInstance()->fileExists(elem->get<std::string>(name)))
			setPath(mState, static_cast<uint8_t>(index), elem->get<std::string>(name));
	}
}
