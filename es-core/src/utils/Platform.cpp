#include "Platform.h"

#include <SDL3/SDL_events.h>

#include <sys/types.h>
#include <unistd.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/stat.h>
#include <arpa/inet.h>
#include <sys/wait.h>
#include <unistd.h>

#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include "Window.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "Scripting.h"
#include "Paths.h"
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "renderers/Renderer.h"

// #define DEVTEST

namespace Utils
{
	namespace Platform
	{
		// Platform information used by themes and the system menu: IP address,
		// battery state, build flavour, architecture and total RAM. Process
		// launching lives in PlatformProcess.cpp and shutdown/restart helpers in
		// PlatformCommands.cpp.
		// An interface that is up and running, other than the loopback
		static bool isActiveInterface(const struct ifaddrs* ifa)
		{
			const unsigned int flags = IFF_UP | IFF_RUNNING;
			return ifa->ifa_addr != nullptr && (ifa->ifa_flags & flags) == flags && (ifa->ifa_flags & IFF_LOOPBACK) == 0;
		}

		// The usable IPv4 address of an interface, or "": linkLocal tells a 169.254 address
		static std::string ipv4Address(const struct ifaddrs* ifa, bool& linkLocal)
		{
			const auto* in = &((const struct sockaddr_in*)ifa->ifa_addr)->sin_addr;
			const uint32_t address = ntohl(in->s_addr);
			if (address == INADDR_ANY || address == INADDR_BROADCAST || (address >> 24) == 127 || IN_MULTICAST(address))
				return "";

			char buffer[INET_ADDRSTRLEN];
			if (inet_ntop(AF_INET, in, buffer, INET_ADDRSTRLEN) == nullptr)
				return "";

			linkLocal = (address & 0xffff0000) == 0xa9fe0000;
			return buffer;
		}

		// The usable IPv6 address of an interface, or "" (no link-local address)
		static std::string ipv6Address(const struct ifaddrs* ifa)
		{
			const auto* in6 = &((const struct sockaddr_in6*)ifa->ifa_addr)->sin6_addr;
			if (IN6_IS_ADDR_UNSPECIFIED(in6) || IN6_IS_ADDR_LOOPBACK(in6) || IN6_IS_ADDR_MULTICAST(in6) || IN6_IS_ADDR_LINKLOCAL(in6))
				return "";

			char buffer[INET6_ADDRSTRLEN];
			if (inet_ntop(AF_INET6, in6, buffer, INET6_ADDRSTRLEN) == nullptr)
				return "";

			return buffer;
		}

		// The address of the first active interface, whatever its name: a configured IPv4 address,
		// else a link-local one, else IPv6
		std::string queryIPAddress()
		{
#ifdef DEVTEST
			return "127.0.0.1";
#endif

			struct ifaddrs* ifAddrStruct = nullptr;
			if (getifaddrs(&ifAddrStruct) != 0)
				return "";

			std::string result;
			for (auto* ifa = ifAddrStruct; ifa != nullptr; ifa = ifa->ifa_next)
			{
				if (!isActiveInterface(ifa) || ifa->ifa_addr->sa_family != AF_INET)
					continue;

				bool linkLocal = false;
				const std::string address = ipv4Address(ifa, linkLocal);
				if (!address.empty() && (result.empty() || !linkLocal))
					result = address;
				if (!address.empty() && !linkLocal)
					break;
			}

			for (auto* ifa = ifAddrStruct; result.empty() && ifa != nullptr; ifa = ifa->ifa_next)
				if (isActiveInterface(ifa) && ifa->ifa_addr->sa_family == AF_INET6)
					result = ipv6Address(ifa);

			freeifaddrs(ifAddrStruct);
			return result;
		}

		BatteryInformation queryBatteryInformation()
		{
			BatteryInformation ret;
			ret.hasBattery = false;
			ret.isCharging = false;
			ret.level = 0;

#ifdef DEVTEST
			ret.hasBattery = true;
			ret.isCharging = true;
			ret.level = 33;

			time_t clockNow = time(0);
			struct tm clockTstruct = *localtime(&clockNow);
			ret.level = clockTstruct.tm_min;

			return ret;
#endif

			static std::string batteryStatusPath;
			static std::string batteryCapacityPath;
			static std::string batteryCurrChargePath;
			static std::string batteryMaxChargePath;
			static std::string batteryCurrentPath;

			// Find battery path - only at the first call
			if (batteryStatusPath.empty())
			{
				std::string batteryRootPath;
				std::string fuelgaugeRootPath;
				std::string chargerRootPath;

				auto files = Utils::FileSystem::getDirContent("/sys/class/power_supply");
				for (const auto& file : files)
				{
					if ((Utils::String::toLower(file).find("/bat") != std::string::npos) && (batteryRootPath.empty()))
						batteryRootPath = file;

					// Qualcomm devices use "qcom-battery"
					if ((Utils::String::toLower(file).find("/qcom-battery") != std::string::npos) && (batteryRootPath.empty()))
						batteryRootPath = file;

					if ((Utils::String::toLower(file).find("fuel") != std::string::npos) && (fuelgaugeRootPath.empty()))
						fuelgaugeRootPath = file;

					if ((Utils::String::toLower(file).find("charger") != std::string::npos) && (chargerRootPath.empty()))
						chargerRootPath = file;
				}

				// Some laptops name their battery after the ACPI device (BAPM), so fall back to its type; skip pad batteries
				if (batteryRootPath.empty() && fuelgaugeRootPath.empty())
				{
					for (const auto& file : files)
					{
						if (Utils::String::trim(Utils::FileSystem::readAllText(file + "/type")) == "Battery" &&
						    Utils::String::trim(Utils::FileSystem::readAllText(file + "/scope")) != "Device")
						{
							batteryRootPath = file;
							break;
						}
					}
				}

				// If there's no battery device, look for discrete charger and fuel gauge
				if (batteryRootPath.empty())
				{
					if (!fuelgaugeRootPath.empty())
					{
						batteryCurrChargePath = fuelgaugeRootPath + "/charge_now";
						batteryMaxChargePath = fuelgaugeRootPath + "/charge_full";
						batteryCapacityPath = ".";
						batteryCurrentPath = ".";
						// If there's a fuel gauge without "charge_now" or "charge_full" property, don't poll it
						if ((!Utils::FileSystem::exists(batteryCurrChargePath)) || (!Utils::FileSystem::exists(batteryMaxChargePath)))
						{
							batteryCurrChargePath = ".";
							batteryMaxChargePath = ".";
						}
					}
					if (!chargerRootPath.empty())
						batteryStatusPath = chargerRootPath + "/status";
					else
						batteryStatusPath = ".";
				}
				else
				{
					batteryStatusPath = batteryRootPath + "/status";
					batteryCapacityPath = batteryRootPath + "/capacity";
					batteryCurrentPath = batteryRootPath + "/current_avg";
				}
			}

			if ((batteryStatusPath.length() <= 1) && (batteryCurrChargePath.length() <= 1))
			{
				ret.hasBattery = false;
				ret.isCharging = false;
				ret.level = 0;
			}
			else
			{
				ret.hasBattery = true;
				std::string chargerStatus;
				chargerStatus = Utils::String::replace(Utils::FileSystem::readAllText(batteryStatusPath), "\n", "");
				ret.isCharging = ((chargerStatus != "Not charging") && (chargerStatus != "Discharging"));

				if (batteryCurrentPath.length() > 1 && Utils::FileSystem::exists(batteryCurrentPath))
				{
					int currentVal = Utils::String::toInteger(Utils::FileSystem::readAllText(batteryCurrentPath));
					if (currentVal > 0)
						ret.isCharging = true;
				}

				// If reading from fuel gauge, we have to calculate remaining charge
				if (batteryCapacityPath.length() <= 1)
				{
					if ((!batteryCurrChargePath.empty()) && (!batteryMaxChargePath.empty()))
					{
						float now = std::stof(Utils::FileSystem::readAllText(batteryCurrChargePath).c_str());
						float full = std::stof(Utils::FileSystem::readAllText(batteryMaxChargePath).c_str());
						ret.level = int(round((now / full) * 100));
					}
				}
				else
				{
					std::ifstream file(batteryCapacityPath);
					if (file.is_open())
					{
						std::string buffer;
						std::getline(file, buffer);
						file.close();
						if (!buffer.empty())
						{
							ret.level = Utils::String::toInteger(buffer);
						}
						else
						{
							LOG(LogError) << "Error reading: " << batteryCapacityPath;
						}
					}
					else
					{
						LOG(LogError) << "Error opening: " << batteryCapacityPath;
					}
				}
			}

			return ret;
		}

		bool isBuildroot()
		{
			static const bool cached = []()
			{
				std::ifstream f("/etc/os-release");
				if (!f)
					return false;

				std::string line;
				while (std::getline(f, line))
					if (line == "ID=buildroot")
						return true;

				return false;
			}();

			return cached;
		}

		std::string getArchString()
		{
#if defined(__x86_64__)
			return "x86_64";
#elif defined(__aarch64__)
			// Raspberry Pi boards expose their model in the device tree
			std::string model = Utils::FileSystem::readAllText("/proc/device-tree/model");
			if (model.find("Raspberry Pi 5") != std::string::npos || model.find("Compute Module 5") != std::string::npos)
				return "rpi5";
			if (model.find("Raspberry Pi 4") != std::string::npos || model.find("Raspberry Pi 400") != std::string::npos || model.find("Compute Module 4") != std::string::npos)
				return "rpi4";
			return "aarch64";
#else
			return "";
#endif
		}

		unsigned long long getTotalSystemMemory()
		{
			long pages = sysconf(_SC_PHYS_PAGES);
			long page_size = sysconf(_SC_PAGE_SIZE);
			if (pages == -1 || page_size == -1)
				return 0;

			return (unsigned long long)pages * (unsigned long long)page_size;
		}
	}   // namespace Platform
}   // namespace Utils
