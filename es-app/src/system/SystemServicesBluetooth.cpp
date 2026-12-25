// Bluetooth page of the services: bluetoothctl lists and describes the devices, pairs them with the
// no-input agent (pads and keyboards), and scans in the background until the caller stops it.
#include "es_rust.h"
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

using Utils::RustText::text;
using Utils::RustText::view;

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

				const std::vector<std::string> texts = Detail::list(ES_SERVICE_BLUETOOTH_DEVICES, out);
				for (size_t i = 0; i + 1 < texts.size(); i += 2)
					result.push_back({ texts[i], texts[i + 1] });
				return result;
			}

			Device info(const std::string& address, const std::string& fallbackName)
			{
				std::string out;
				if (run({ "bluetoothctl", "info", address }, &out) != 0)
					out.clear();

				const EsBluetoothDevice device = es_bluetooth_device(view(out), view(address), view(fallbackName));
				return { text(device.address), text(device.name), text(device.icon), device.paired, device.connected };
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
			const EsBluetoothDevice data = { view(device.address), view(device.name), view(device.icon), device.paired, device.connected };
			std::string xml;
			es_bluetooth_xml(&data, view(status), &xml, Utils::RustText::append);
			return xml;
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
