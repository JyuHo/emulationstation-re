// What a row of the settings needs to be shown: a script of the system, a device, or the value of another row.
#include "guis/SettingsRow.h"

#include "CustomFeatures.h"
#include "Settings.h"
#include "SystemData.h"
#include "VolumeControl.h"
#include "guis/SettingsRowParts.h"
#include "utils/Platform.h"
#include "utils/RustText.h"
#include "views/UIModeController.h"

// Rust asks this question for each row, when the page is made
bool hasSettingsNeed(void* /*context*/, EsSettingsNeed need)
{
	switch (need.kind)
	{
	case EsSettingsNeedKind::Battery:
		return Utils::Platform::queryBatteryInformation().hasBattery;
	case EsSettingsNeedKind::Computer:
#if defined(__x86_64__)
		return true;
#else
		return false;
#endif
	case EsSettingsNeedKind::Mixer:
		return VolumeControl::getInstance()->isAvailable();
	case EsSettingsNeedKind::On:
		return Settings::getInstance()->getBool(Utils::RustText::text(need.key));
	case EsSettingsNeedKind::Off:
		return !Settings::getInstance()->getBool(Utils::RustText::text(need.key));
	case EsSettingsNeedKind::FullInterface:
		return UIModeController::getInstance()->isUIModeFull();
	case EsSettingsNeedKind::Manufacturers:
		return SystemData::IsManufacturerSupported;
	case EsSettingsNeedKind::NoManufacturers:
		return !SystemData::IsManufacturerSupported;
	case EsSettingsNeedKind::NotGlobal:
		return !CustomFeatures::GlobalFeatures.hasGlobalFeature(Utils::RustText::text(need.key));
	default:
		return hasSettingsScript(need.kind);
	}
}
