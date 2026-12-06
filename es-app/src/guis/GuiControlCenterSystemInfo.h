#pragma once

#include <string>

namespace ControlCenterSystem
{
	struct MemoryUsage
	{
		bool available = false;
		double usedGB = 0.0;
		double totalGB = 0.0;
		int percent = 0;
	};

	MemoryUsage readSystemRam();
	MemoryUsage readGpuVram();
	std::string formatUsage(const MemoryUsage& usage);
}   // namespace ControlCenterSystem
