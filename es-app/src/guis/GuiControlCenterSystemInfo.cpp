#include "guis/GuiControlCenterSystemInfo.h"

#include "es_rust_ui_more.h"
#include "utils/RustText.h"

namespace ControlCenterSystem
{
	EsMemory readGpuVram()
	{
		return es_control_center_gpu_vram();
	}

	std::string formatUsage(const EsMemory& usage)
	{
		std::string text;
		if (usage.total > 0)
			es_memory_text(&usage, &text, Utils::RustText::append);
		return text;
	}
}   // namespace ControlCenterSystem
