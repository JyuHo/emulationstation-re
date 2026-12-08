#include "guis/GuiControlCenter.h"

#include "InputConfig.h"
#include "LocaleES.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "utils/FileSystemUtil.h"

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "guis/GuiControlCenterSystemInfo.h"

namespace ControlCenterSystem
{

	MemoryUsage makeUsage(double usedBytes, double totalBytes)
	{
		MemoryUsage usage;
		if (totalBytes <= 0.0)
			return usage;

		const double gigabytes = 1024.0 * 1024.0 * 1024.0;
		usage.available = true;
		usage.totalGB = totalBytes / gigabytes;
		usage.usedGB = std::clamp(usedBytes, 0.0, totalBytes) / gigabytes;
		usage.percent = static_cast<int>(std::lround(std::clamp(usedBytes / totalBytes, 0.0, 1.0) * 100.0));
		return usage;
	}

	bool readNumberFile(const std::string& path, double& value)
	{
		std::ifstream file(path);
		return static_cast<bool>(file >> value);
	}

	MemoryUsage readSystemRam()
	{
		std::ifstream file("/proc/meminfo");
		std::string key;
		std::string unit;
		double value = 0.0;
		double totalKb = 0.0;
		double availableKb = 0.0;
		double freeKb = 0.0;

		while (file >> key >> value >> unit)
		{
			if (key == "MemTotal:")
				totalKb = value;
			else if (key == "MemAvailable:")
				availableKb = value;
			else if (key == "MemFree:")
				freeKb = value;
		}

		if (availableKb <= 0.0)
			availableKb = freeKb;

		return makeUsage((totalKb - availableKb) * 1024.0, totalKb * 1024.0);
	}

	MemoryUsage readGpuVram()
	{
		// The footer refreshes once per second. Probing eight sysfs card entries is
		// cheap, but spawning nvidia-smi is not: keep its answer for five seconds
		// and remember which backend answered so sysfs is not scanned forever.
		enum class Backend
		{
			Unknown,
			Sysfs,
			Nvidia,
		};

		static Backend backend = Backend::Unknown;
		static MemoryUsage nvidiaUsage;
		static std::chrono::steady_clock::time_point nvidiaChecked;

		if (backend != Backend::Nvidia)
		{
			// amdgpu and the other DRM drivers expose the dedicated VRAM counters in sysfs.
			double bestTotalBytes = 0.0;
			MemoryUsage best;
			for (int card = 0; card < 8; ++card)
			{
				const std::string base = "/sys/class/drm/card" + std::to_string(card) + "/device/";
				double totalBytes = 0.0;
				double usedBytes = 0.0;
				if (readNumberFile(base + "mem_info_vram_total", totalBytes) &&
				    readNumberFile(base + "mem_info_vram_used", usedBytes) && totalBytes > bestTotalBytes)
				{
					bestTotalBytes = totalBytes;
					best = makeUsage(usedBytes, totalBytes);
				}
			}

			if (best.available)
			{
				backend = Backend::Sysfs;
				return best;
			}

			backend = Backend::Nvidia;
		}

		const auto now = std::chrono::steady_clock::now();
		if (nvidiaChecked.time_since_epoch().count() == 0 || now - nvidiaChecked >= std::chrono::seconds(5))
		{
			nvidiaChecked = now;
			nvidiaUsage = MemoryUsage();

			// NVIDIA does not expose the used VRAM through sysfs.
			FILE* pipe = popen("nvidia-smi --query-gpu=memory.total,memory.used --format=csv,noheader,nounits 2>/dev/null", "r");   // NOLINT(bugprone-command-processor): fixed command
			if (pipe != nullptr)
			{
				char line[128];
				if (fgets(line, sizeof(line), pipe) != nullptr)
				{
					std::istringstream values(line);
					double totalMb = 0.0;
					double usedMb = 0.0;
					char comma = 0;
					if (values >> totalMb >> comma >> usedMb && comma == ',')
						nvidiaUsage = makeUsage(usedMb * 1024.0 * 1024.0, totalMb * 1024.0 * 1024.0);
				}
				pclose(pipe);
			}
		}

		return nvidiaUsage;
	}

	std::string formatUsage(const MemoryUsage& usage)
	{
		char buffer[64];
		std::snprintf(buffer, sizeof(buffer), "%.1f/%.1f GB  %d%%", usage.usedGB, usage.totalGB, usage.percent);
		return buffer;
	}
}   // namespace ControlCenterSystem
