#include "BatteryLevelWatcher.h"

#include "es_rust_core_socle.h"

bool BatteryLevelWatcher::check()
{
	auto batteryInfo = Utils::Platform::queryBatteryInformation();
	const EsCoreBatteryInfo previous = { mBatteryInfo.hasBattery, mBatteryInfo.level, mBatteryInfo.isCharging };
	const EsCoreBatteryInfo next = { batteryInfo.hasBattery, batteryInfo.level, batteryInfo.isCharging };
	const bool changed = es_core_battery_changed(&previous, &next);
	mBatteryInfo = batteryInfo;
	return changed;
}
