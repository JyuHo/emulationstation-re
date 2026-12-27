#include "guis/GuiControlCenterSystemInfo.h"

#include "utils/RustText.h"

#include <chrono>

namespace ControlCenterSystem
{
	EsMemory readGpuVram()
	{
		// The footer refreshes once per second. Reading eight sysfs entries is cheap, but spawning
		// nvidia-smi is not: keep its answer for five seconds, and remember that sysfs has no answer.
		static bool isNvidia = false;
		static EsMemory nvidia = {};
		static std::chrono::steady_clock::time_point nvidiaChecked;

		if (!isNvidia)
		{
			const EsMemory cards = es_memory_of_cards();
			if (cards.total > 0)
				return cards;

			isNvidia = true;
			nvidia = es_memory_of_nvidia();
			nvidiaChecked = std::chrono::steady_clock::now();
		}
		else if (std::chrono::steady_clock::now() - nvidiaChecked >= std::chrono::seconds(5))
		{
			nvidia = es_memory_of_nvidia();
			nvidiaChecked = std::chrono::steady_clock::now();
		}

		return nvidia;
	}

	std::string formatUsage(const EsMemory& usage)
	{
		std::string text;
		if (usage.total > 0)
			es_memory_text(&usage, &text, Utils::RustText::append);
		return text;
	}
}   // namespace ControlCenterSystem
