// The FFI calls behind SystemDataSort.cpp.
#include "SystemDataSortHost.h"

#include "es_rust_system_settings.h"
#include "utils/RustText.h"

namespace
{
	void setViewModeUpdate(void* out, const EsSystemViewModeChange* change) noexcept
	{
		auto& update = *static_cast<SystemViewModeUpdate*>(out);
		update.changed = change->changed;
		update.mode = Utils::RustText::text(change->mode);
		update.defaultView = Utils::RustText::text(change->defaultView);
		update.gridSize = Utils::RustText::text(change->gridSize);
	}
}   // namespace

SystemViewModeUpdate systemViewModeChange(const std::string& currentMode, const std::string& requestedMode, float currentX, float currentY,
    float requestedX, float requestedY, const std::string& grid)
{
	using Utils::RustText::view;

	SystemViewModeUpdate update;
	es_system_view_mode_change(view(currentMode), view(requestedMode), currentX, currentY, requestedX, requestedY, view(grid), &update,
	    setViewModeUpdate);
	return update;
}

std::string systemSettingKey(const std::string& system, const char* setting)
{
	std::string key;
	es_system_setting_key(Utils::RustText::view(system), Utils::RustText::view(setting), &key, Utils::RustText::append);
	return key;
}
