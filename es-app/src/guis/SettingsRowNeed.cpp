// What a row of the settings needs to be shown: a script of the system, a device, or the value of another row.
#include "guis/SettingsRow.h"

#include "ApiSystem.h"
#include "CustomFeatures.h"
#include "Settings.h"
#include "VolumeControl.h"
#include "utils/Platform.h"
#include "utils/RustText.h"

namespace
{
	bool hasScript(ApiSystem::ScriptId script)
	{
		return ApiSystem::getInstance()->isScriptingSupported(script);
	}
}   // namespace

// Rust asks this question for each row, when the page is made
bool hasSettingsNeed(void* /*context*/, EsSettingsNeed need)
{
	switch (need.kind)
	{
	case EsSettingsNeedKind::Battery:
		return Utils::Platform::queryBatteryInformation().hasBattery;
	case EsSettingsNeedKind::BiosScript:
		return hasScript(ApiSystem::BIOSINFORMATION);
	case EsSettingsNeedKind::GameSettingsScript:
		return hasScript(ApiSystem::GAMESETTINGS);
	case EsSettingsNeedKind::Computer:
#if defined(__x86_64__)
		return true;
#else
		return false;
#endif
	case EsSettingsNeedKind::Mixer:
		return VolumeControl::getInstance()->isAvailable();
	case EsSettingsNeedKind::DecorationsScript:
		return hasScript(ApiSystem::DECORATIONS);
	case EsSettingsNeedKind::SuspendScript:
		return hasScript(ApiSystem::SUSPEND);
	case EsSettingsNeedKind::NoSuspendScript:
		return !hasScript(ApiSystem::SUSPEND);
	case EsSettingsNeedKind::On:
		return Settings::getInstance()->getBool(Utils::RustText::text(need.key));
	case EsSettingsNeedKind::Off:
		return !Settings::getInstance()->getBool(Utils::RustText::text(need.key));
	case EsSettingsNeedKind::ResolutionScript:
		return hasScript(ApiSystem::RESOLUTION);
	case EsSettingsNeedKind::NotGlobal:
		return !CustomFeatures::GlobalFeatures.hasGlobalFeature(Utils::RustText::text(need.key));
	default:
		return false;   // only the page knows
	}
}
