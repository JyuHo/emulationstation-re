#include "utils/WaylandUtil.h"

#include "utils/Environment.h"

#include <cstdlib>

namespace Wayland
{
	namespace
	{
		const char* nonEmpty(const char* value)
		{
			return value != nullptr && *value != '\0' ? value : nullptr;
		}
	}   // namespace

	std::string getDisplayName()
	{
		if (const char* wayland = nonEmpty(std::getenv("WAYLAND_DISPLAY")))
			return wayland;

		if (const char* gamescope = nonEmpty(std::getenv("GAMESCOPE_WAYLAND_DISPLAY")))
			return gamescope;

		return {};
	}

	bool isAvailable()
	{
		return !getDisplayName().empty();
	}

	void ensureDisplayEnv()
	{
		if (nonEmpty(std::getenv("WAYLAND_DISPLAY")) != nullptr)
			return;

		if (const char* gamescope = nonEmpty(std::getenv("GAMESCOPE_WAYLAND_DISPLAY")))
			Utils::setEnvironment("WAYLAND_DISPLAY", gamescope);
	}
}   // namespace Wayland
