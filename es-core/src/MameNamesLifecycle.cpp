#include "MameNames.h"

#include <mutex>

// Singleton lifetime. The parser itself lives in MameNames.cpp; the device
// predicates live in MameNamesDevices.cpp.
std::atomic<MameNames*> MameNames::sInstance{ nullptr };

namespace
{
	std::mutex sInstanceMutex;
}

// Arcade ROM names and control types; device predicates are in
// MameNamesDevices.cpp.
void MameNames::init()
{
	if (sInstance.load(std::memory_order_acquire) != nullptr)
		return;

	std::lock_guard<std::mutex> lock(sInstanceMutex);
	if (sInstance.load(std::memory_order_relaxed) == nullptr)
		sInstance.store(new MameNames(), std::memory_order_release);

}   // init

void MameNames::deinit()
{
	std::lock_guard<std::mutex> lock(sInstanceMutex);
	delete sInstance.exchange(nullptr);

}   // deinit

MameNames* MameNames::getInstance()
{
	init();
	return sInstance.load(std::memory_order_acquire);

}   // getInstance
