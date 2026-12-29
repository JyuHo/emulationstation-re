// Windows has its own page to pair the pads.
#include "system/SystemServices.h"

namespace SystemServices::Bluetooth
{
	bool isAvailable()
	{
		return false;
	}

	bool setPowered(bool)
	{
		return false;
	}

	std::vector<Device> devices()
	{
		return {};
	}

	std::vector<Device> pairedDevices()
	{
		return {};
	}

	bool pair(const std::string&)
	{
		return false;
	}

	bool connect(const std::string&)
	{
		return false;
	}

	bool disconnect(const std::string&)
	{
		return false;
	}

	bool remove(const std::string&)
	{
		return false;
	}

	void scan(const std::function<void(const Device&)>&, const std::atomic<bool>&) {}

	bool pairInputDevices(const std::function<void(const std::string&)>&)
	{
		return false;
	}
}   // namespace SystemServices::Bluetooth
