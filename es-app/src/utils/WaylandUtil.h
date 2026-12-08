#pragma once

#include <string>

namespace Wayland
{
	// Name of the Wayland display to connect to. Prefers WAYLAND_DISPLAY and
	// falls back to GAMESCOPE_WAYLAND_DISPLAY used by Steam Game Mode.
	std::string getDisplayName();

	// True when either WAYLAND_DISPLAY or GAMESCOPE_WAYLAND_DISPLAY is set.
	bool isAvailable();

	// Exports GAMESCOPE_WAYLAND_DISPLAY as WAYLAND_DISPLAY when the latter is
	// missing, so libraries that only know WAYLAND_DISPLAY can connect.
	void ensureDisplayEnv();
}   // namespace Wayland
