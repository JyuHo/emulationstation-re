// Bluetooth page of the services: bluetoothctl lists and describes the devices, pairs them with the
// no-input agent (pads and keyboards), and scans in the background until the caller stops it.
#include "system/SystemServices.h"
#include "system/SystemServicesInternal.h"

#include "utils/StringUtil.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace SystemServices
{
	namespace Bluetooth
	{
		namespace
		{
			std::vector<std::pair<std::string, std::string>> listAddresses()
			{
				std::vector<std::pair<std::string, std::string>> result;
				std::string out;
				if (run({ "bluetoothctl", "devices" }, &out) != 0)
					return result;

				// "Device AA:BB:CC:DD:EE:FF Name with spaces"
				for (const auto& line : Detail::lines(out))
				{
					if (!Utils::String::startsWith(line, "Device "))
						continue;

					auto rest = line.substr(7);
					auto space = rest.find(' ');
					auto address = rest.substr(0, space);
					auto name = space == std::string::npos ? address : rest.substr(space + 1);
					result.push_back({ address, name });
				}
				return result;
			}

			Device info(const std::string& address, const std::string& fallbackName)
			{
				Device device;
				device.address = address;
				device.name = fallbackName;

				std::string out;
				if (run({ "bluetoothctl", "info", address }, &out) != 0)
					return device;

				for (auto line : Detail::lines(out))
				{
					line = Utils::String::trim(line);
					auto colon = line.find(": ");
					if (colon == std::string::npos)
						continue;

					auto key = line.substr(0, colon);
					auto value = line.substr(colon + 2);
					if (key == "Alias" || (key == "Name" && device.name == address))
						device.name = value;
					else if (key == "Icon")
						device.icon = value;
					else if (key == "Paired")
						device.paired = value == "yes";
					else if (key == "Connected")
						device.connected = value == "yes";
				}
				return device;
			}

			bool isInputDevice(const Device& device)
			{
				return Utils::String::startsWith(device.icon, "input-");
			}
		}   // namespace

		bool isAvailable()
		{
			return hasCommand("bluetoothctl");
		}

		bool setPowered(bool powered)
		{
			return run({ "bluetoothctl", "power", powered ? "on" : "off" }) == 0;
		}

		std::vector<Device> devices()
		{
			std::vector<Device> result;
			for (const auto& entry : listAddresses())
				result.push_back(info(entry.first, entry.second));
			return result;
		}

		std::vector<Device> pairedDevices()
		{
			auto all = devices();
			all.erase(std::remove_if(all.begin(), all.end(), [](const Device& d)
			              { return !d.paired; }),
			    all.end());
			return all;
		}

		std::string toXml(const Device& device, const std::string& status)
		{
			std::string xml = "<device id=\"" + Detail::xmlEscape(device.address) + "\" name=\"" + Detail::xmlEscape(device.name) +
			    "\" type=\"" + Detail::xmlEscape(device.icon) + "\" connected=\"" + (device.connected ? "yes" : "no") + "\"";
			if (!status.empty())
				xml += " status=\"" + status + "\"";
			return xml + " />";
		}

		bool pair(const std::string& address)
		{
			// Pads and keyboards pair without a PIN; NoInputNoOutput accepts "just works" pairing
			if (run({ "bluetoothctl", "--agent", "NoInputNoOutput", "--timeout", "30", "pair", address }) != 0)
				return false;

			run({ "bluetoothctl", "trust", address });
			return connect(address);
		}

		bool connect(const std::string& address)
		{
			return run({ "bluetoothctl", "--timeout", "15", "connect", address }) == 0;
		}

		bool disconnect(const std::string& address)
		{
			return run({ "bluetoothctl", "disconnect", address }) == 0;
		}

		bool remove(const std::string& address)
		{
			return run({ "bluetoothctl", "remove", address }) == 0;
		}

		void scan(const std::function<void(const std::string&)>& onDevice, const std::atomic<bool>& stop)
		{
			setPowered(true);

			// bluetoothctl keeps discovering for as long as it runs
			pid_t scanner = Detail::spawn({ "bluetoothctl", "--timeout", "300", "scan", "on" }, nullptr);

			std::set<std::string> seen;
			for (const auto& device : pairedDevices())
				seen.insert(device.address);

			while (!stop)
			{
				for (const auto& entry : listAddresses())
				{
					if (stop || seen.count(entry.first))
						continue;

					auto device = info(entry.first, entry.second);
					if (device.paired)
						continue;

					seen.insert(device.address);
					if (onDevice)
						onDevice(toXml(device));
				}

				for (int i = 0; i < 20 && !stop; ++i)
					std::this_thread::sleep_for(std::chrono::milliseconds(100));
			}

			if (scanner > 0)
			{
				kill(scanner, SIGTERM);
				Detail::waitFor(scanner);
			}
			run({ "bluetoothctl", "scan", "off" });
		}

		bool pairInputDevices(const std::function<void(const std::string&)>& progress)
		{
			std::atomic<bool> stop{ false };
			std::vector<Device> found;

			std::thread timer([&stop]
			    {
				for (int i = 0; i < 150 && !stop; ++i) // 15 seconds of discovery
					std::this_thread::sleep_for(std::chrono::milliseconds(100));
				stop = true; });

			scan([&found, &progress](const std::string& xml)
			    {
				auto address = Utils::String::extractString(xml, "id=\"", "\"", false);
				auto device = info(address, address);
				if (isInputDevice(device))
				{
					found.push_back(device);
					if (progress)
						progress(device.name);
				} }, stop);
			timer.join();

			bool paired = false;
			for (const auto& device : found)
			{
				if (progress)
					progress("Pairing " + device.name);
				paired |= pair(device.address);
			}

			if (progress && found.empty())
				progress("No new Bluetooth controller found");

			return paired || found.empty();
		}
	}   // namespace Bluetooth
}   // namespace SystemServices
