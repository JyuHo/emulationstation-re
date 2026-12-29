#include "components/BatteryTextComponent.h"

#include "Settings.h"
#include "es_rust_status_icons.h"
#include "utils/Platform.h"
#include "utils/RustText.h"
#include "watchers/BatteryLevelWatcher.h"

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
}   // namespace

BatteryTextComponent::BatteryTextComponent(Window* window)
    : TextComponent(window), mState(es_battery_text_new())
{
	WatchersManager::getInstance()->RegisterNotify(this);

	BatteryLevelWatcher* watcher = WatchersManager::GetComponent<BatteryLevelWatcher>();
	if (watcher != nullptr)
		es_battery_text_set_battery(mState, view(watcher->getBatteryInfo()));
}

BatteryTextComponent::~BatteryTextComponent()
{
	WatchersManager::getInstance()->UnregisterNotify(this);
	es_battery_text_free(mState);
}

void BatteryTextComponent::OnWatcherChanged(IWatcher* component)
{
	BatteryLevelWatcher* watcher = dynamic_cast<BatteryLevelWatcher*>(component);
	if (watcher != nullptr)
		es_battery_text_set_battery(mState, view(watcher->getBatteryInfo()));
}

void BatteryTextComponent::update(int deltaTime)
{
	TextComponent::update(deltaTime);

	EsBatteryTextUpdate update = {};
	std::string batteryText;
	es_battery_text_update(mState, Utils::RustText::view(Settings::getInstance()->getString("ShowBattery")), queryBattery, &update, &batteryText, Utils::RustText::append);
	if (!update.updated)
		return;

	setVisible(update.visible);

	float sx = mSize.x();

	mAutoCalcExtent.x() = 1;

	setText(batteryText);

	if (mSize.x() != sx)
	{
		auto sz = mSize;
		mSize.x() = sx;
		setSize(sz);
	}
}
