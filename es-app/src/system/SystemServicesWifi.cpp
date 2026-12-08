// Wi-Fi page of the services: nmcli reports the radio state and the networks, and connecting
// either uses the profile NetworkManager already knows or creates one with the typed key.
#include "system/SystemServices.h"
#include "system/SystemServicesInternal.h"

#include <algorithm>
#include <string>
#include <vector>

namespace SystemServices
{
	namespace Wifi
	{
		bool isAvailable()
		{
			return hasCommand("nmcli");
		}

		bool isEnabled()
		{
			std::string out;
			return run({ "nmcli", "radio", "wifi" }, &out) == 0 && Detail::firstLine(out) == "enabled";
		}

		bool setEnabled(bool enabled)
		{
			return run({ "nmcli", "radio", "wifi", enabled ? "on" : "off" }) == 0;
		}

		std::vector<std::string> networks(bool rescan)
		{
			std::vector<std::string> result;
			std::string out;
			if (run({ "nmcli", "--terse", "--fields", "SSID", "device", "wifi", "list", "--rescan", rescan ? "yes" : "no" }, &out) != 0)
				return result;

			for (const auto& line : Detail::lines(out))
			{
				auto ssid = Detail::splitTerse(line)[0];
				if (!ssid.empty() && std::find(result.begin(), result.end(), ssid) == result.end())
					result.push_back(ssid);
			}
			return result;
		}

		std::string connectedSsid()
		{
			std::string out;
			if (run({ "nmcli", "--terse", "--fields", "ACTIVE,SSID", "device", "wifi", "list", "--rescan", "no" }, &out) != 0)
				return "";

			for (const auto& line : Detail::lines(out))
			{
				auto fields = Detail::splitTerse(line);
				if (fields.size() >= 2 && fields[0] == "yes")
					return fields[1];
			}
			return "";
		}

		bool connect(const std::string& ssid, const std::string& key)
		{
			if (ssid.empty())
				return false;

			std::vector<std::string> argv = { "nmcli", "--wait", "30", "device", "wifi", "connect", ssid };
			if (!key.empty())
			{
				argv.push_back("password");
				argv.push_back(key);
			}

			if (run(argv) == 0)
				return true;

			// Hidden network, or a profile NetworkManager already knows under that name
			return run({ "nmcli", "--wait", "30", "connection", "up", "id", ssid }) == 0;
		}
	}   // namespace Wifi
}   // namespace SystemServices
