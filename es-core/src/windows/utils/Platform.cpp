// What the themes and the system menu show of the computer: its address, its battery and its memory.
#include "utils/Platform.h"

#include <SDL3/SDL_cpuinfo.h>
#include <SDL3/SDL_power.h>

#include <winsock2.h>
#include <ws2tcpip.h>

#include <iphlpapi.h>

#include <algorithm>
#include <array>
#include <vector>

namespace Utils
{
	namespace Platform
	{
		static std::vector<char> readAdapters(ULONG family)
		{
			constexpr ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS;
			ULONG size = 32768;
			std::vector<char> data;
			ULONG result = ERROR_BUFFER_OVERFLOW;
			for (int attempt = 0; attempt < 3 && result == ERROR_BUFFER_OVERFLOW; ++attempt)
			{
				data.resize(size);
				result = GetAdaptersAddresses(family, flags, nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(data.data()), &size);
			}
			if (result != ERROR_SUCCESS)
				data.clear();
			return data;
		}

		// The address of the first connected adapter that has a gateway: virtual ones have none
		static std::string findAddress(ULONG family)
		{
			const std::vector<char> data = readAdapters(family);
			if (data.empty())
				return "";

			for (const auto* adapter = reinterpret_cast<const IP_ADAPTER_ADDRESSES*>(data.data()); adapter != nullptr; adapter = adapter->Next)
			{
				const auto* address = adapter->FirstUnicastAddress;
				if (adapter->OperStatus != IfOperStatusUp || adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK || adapter->FirstGatewayAddress == nullptr || address == nullptr)
					continue;

				std::array<char, NI_MAXHOST> text{};
				if (getnameinfo(address->Address.lpSockaddr, address->Address.iSockaddrLength, text.data(), text.size(), nullptr, 0, NI_NUMERICHOST) == 0)
					return text.data();
			}
			return "";
		}

		std::string queryIPAddress()
		{
			const std::string address = findAddress(AF_INET);
			return address.empty() ? findAddress(AF_INET6) : address;
		}

		BatteryInformation queryBatteryInformation()
		{
			int percent = 0;
			const SDL_PowerState state = SDL_GetPowerInfo(nullptr, &percent);

			BatteryInformation battery;
			battery.hasBattery = state == SDL_POWERSTATE_ON_BATTERY || state == SDL_POWERSTATE_CHARGING || state == SDL_POWERSTATE_CHARGED;
			battery.isCharging = state == SDL_POWERSTATE_CHARGING || state == SDL_POWERSTATE_CHARGED;
			battery.level = std::max(percent, 0);
			return battery;
		}

		bool isBuildroot()
		{
			return false;
		}

		std::string getArchString()
		{
#if defined(__aarch64__)
			return "aarch64";
#else
			return "x86_64";
#endif
		}

		unsigned long long getTotalSystemMemory()
		{
			return static_cast<unsigned long long>(SDL_GetSystemRAM()) * 1024 * 1024;
		}
	}   // namespace Platform
}   // namespace Utils
