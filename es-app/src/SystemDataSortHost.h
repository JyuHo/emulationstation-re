#pragma once
#ifndef ES_APP_SYSTEM_DATA_SORT_HOST_H
#define ES_APP_SYSTEM_DATA_SORT_HOST_H

#include <string>

// The FFI host of SystemData::setSortId and setSystemViewMode (es-utils/src/system_settings.rs and
// system_view_settings.rs). The glue of the calls stays here so SystemDataSort.cpp only keeps the state.
struct SystemViewModeUpdate
{
	bool changed = false;
	std::string mode;
	std::string defaultView;
	std::string gridSize;
};

SystemViewModeUpdate systemViewModeChange(const std::string& currentMode, const std::string& requestedMode, float currentX, float currentY,
    float requestedX, float requestedY, const std::string& grid);
std::string systemSettingKey(const std::string& system, const char* setting);

#endif   // ES_APP_SYSTEM_DATA_SORT_HOST_H
