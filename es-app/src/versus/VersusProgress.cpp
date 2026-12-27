#include "versus/VersusProgress.h"

#include <chrono>
#include <thread>

bool VersusProgress::pause(int milliseconds) const
{
	const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
	while (std::chrono::steady_clock::now() < end && !isCancelled())
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
	return !isCancelled();
}
