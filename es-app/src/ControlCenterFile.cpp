#include "ControlCenterInternal.h"

#include "utils/FileSystemUtil.h"

#include <SDL3/SDL.h>

namespace ControlCenterDetail
{
	bool waitForFile(const std::string& path, int milliseconds)
	{
		for (int waited = 0; waited < milliseconds; waited += 100)
		{
			if (Utils::FileSystem::exists(path))
				return true;
			SDL_Delay(100);
		}

		return Utils::FileSystem::exists(path);
	}
}   // namespace ControlCenterDetail
