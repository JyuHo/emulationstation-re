#pragma once

#include "es_rust_panel.h"

#include <string>

namespace ControlCenterSystem
{
	EsMemory readGpuVram();
	std::string formatUsage(const EsMemory& usage);
}   // namespace ControlCenterSystem
