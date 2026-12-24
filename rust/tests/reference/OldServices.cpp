// The C++ code that es-utils/src/services.rs replaced: what the commands of the system answer.
#include "reference/OldServices.h"

#include "utils/JsonDocument.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

using SystemServices::run;

namespace OldServices
{
	namespace Detail
	{
		std::vector<std::string> lines(const std::string& text)
		{
			std::vector<std::string> result;
			std::istringstream stream(text);
			std::string line;
			while (std::getline(stream, line))
			{
				if (!line.empty() && line.back() == '\r')
					line.pop_back();
				if (!line.empty())
					result.push_back(line);
			}
			return result;
		}

		std::string firstLine(const std::string& text)
		{
			auto all = lines(text);
			return all.empty() ? "" : Utils::String::trim(all.front());
		}

		std::vector<std::string> splitTerse(const std::string& line)
		{
			std::vector<std::string> fields(1);
			for (size_t i = 0; i < line.size(); ++i)
			{
				if (line[i] == '\\' && i + 1 < line.size())
					fields.back() += line[++i];
				else if (line[i] == ':')
					fields.emplace_back();
				else
					fields.back() += line[i];
			}
			return fields;
		}

		bool parseJson(const std::string& text, Utils::Json::Document& doc)
		{
			return doc.parse(text) && doc.root().isArray();
		}

		std::string jsonString(const Utils::Json::Value& object, const char* key)
		{
			return object[key].text();
		}

		std::string xmlEscape(const std::string& text)
		{
			std::string result;
			for (char c : text)
			{
				switch (c)
				{
				case '"': result += "&quot;"; break;
				case '<': result += "&lt;"; break;
				case '>': result += "&gt;"; break;
				case '&': result += "&amp;"; break;
				default: result += c; break;
				}
			}
			return result;
		}
	}   // namespace Detail

	namespace Wifi
	{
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
	}   // namespace Wifi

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
		}   // namespace

		std::vector<Device> devices()
		{
			std::vector<Device> result;
			for (const auto& entry : listAddresses())
				result.push_back(info(entry.first, entry.second));
			return result;
		}

		std::string toXml(const Device& device, const std::string& status)
		{
			std::string xml = "<device id=\"" + Detail::xmlEscape(device.address) + "\" name=\"" + Detail::xmlEscape(device.name) +
			    "\" type=\"" + Detail::xmlEscape(device.icon) + "\" connected=\"" + (device.connected ? "yes" : "no") + "\"";
			if (!status.empty())
				xml += " status=\"" + status + "\"";
			return xml + " />";
		}
	}   // namespace Bluetooth

	namespace TimeZone
	{
		std::vector<std::string> list()
		{
			std::string out;
			if (run({ "timedatectl", "list-timezones" }, &out) != 0)
				return {};
			return Detail::lines(out);
		}

		std::string current()
		{
			std::string out;
			if (run({ "timedatectl", "show", "--property=Timezone", "--value" }, &out) == 0)
				return Detail::firstLine(out);
			return "";
		}
	}   // namespace TimeZone

	namespace Audio
	{
		namespace
		{
			constexpr char PROFILE_SEPARATOR = '|';

			// "what" is sinks or cards: the answer is an array, with one object for each of them
			bool listJson(const char* what, Utils::Json::Document& doc)
			{
				std::string out;
				return run({ "pactl", "--format=json", "list", what }, &out) == 0 && Detail::parseJson(out, doc);
			}

			// The card of the sink that plays now: pactl gives the name of the sink, and the list of the sinks
			// says which card each one belongs to. Empty when it is not known.
			std::string defaultSinkCard()
			{
				std::string sink;
				if (run({ "pactl", "get-default-sink" }, &sink) != 0)
					return "";
				sink = Detail::firstLine(sink);

				Utils::Json::Document sinks;
				if (!listJson("sinks", sinks))
					return "";

				for (const Utils::Json::Value& s : sinks.root().children())
				{
					if (Detail::jsonString(s, "name") == sink && s["properties"].exists())
						return Detail::jsonString(s["properties"], "device.name");
				}
				return "";
			}
		}   // namespace

		std::vector<std::string> outputs()
		{
			std::vector<std::string> result = { "auto\tAuto" };

			Utils::Json::Document sinks;
			if (!listJson("sinks", sinks))
				return result;

			for (const Utils::Json::Value& sink : sinks.root().children())
			{
				auto name = Detail::jsonString(sink, "name");
				auto description = Detail::jsonString(sink, "description");
				if (!name.empty())
					result.push_back(name + "\t" + (description.empty() ? name : description));   // NOLINT(performance-inefficient-string-concatenation)
			}
			return result;
		}

		std::string currentOutput()
		{
			std::string out;
			if (run({ "pactl", "get-default-sink" }, &out) != 0)
				return "";
			return Detail::firstLine(out);
		}

		std::vector<std::string> profiles()
		{
			std::vector<std::string> result = { "auto\tAuto" };

			Utils::Json::Document cards;
			if (!listJson("cards", cards))
				return result;

			for (const Utils::Json::Value& card : cards.root().children())
			{
				auto cardName = Detail::jsonString(card, "name");
				std::string cardLabel = cardName;
				if (!Detail::jsonString(card["properties"], "device.description").empty())
					cardLabel = Detail::jsonString(card["properties"], "device.description");

				if (cardName.empty() || !card["profiles"].isObject())
					continue;

				for (const Utils::Json::Value& profile : card["profiles"].children())
				{
					if (!profile["available"].boolean(true))
						continue;

					std::string profileName = profile.name();
					auto description = Detail::jsonString(profile, "description");
					result.push_back(cardName + PROFILE_SEPARATOR + profileName + "\t" + cardLabel + " - " + (description.empty() ? profileName : description));   // NOLINT(performance-inefficient-string-concatenation)
				}
			}
			return result;
		}

		// The profile of the card that plays now, or of the first one that has a profile
		std::string currentProfile()
		{
			auto cardName = defaultSinkCard();

			Utils::Json::Document cards;
			if (!listJson("cards", cards))
				return "";

			for (const Utils::Json::Value& card : cards.root().children())
			{
				auto name = Detail::jsonString(card, "name");
				if (!cardName.empty() && name != cardName)
					continue;

				auto active = Detail::jsonString(card, "active_profile");
				if (!active.empty())
					return name + PROFILE_SEPARATOR + active;   // NOLINT(performance-inefficient-string-concatenation)
			}
			return "";
		}
	}   // namespace Audio

	namespace Keyboard
	{
		namespace
		{
			// "! layout" / "! variant" sections of xkeyboard-config's rules list, as "code\tlabel".
			// A variant line reads "  azerty          fr: French (AZERTY)".
			std::vector<std::string> xkbList(const std::string& section, const std::string& layout)
			{
				const char* root = getenv("XKB_CONFIG_ROOT");
				std::ifstream in(std::string(root != nullptr && *root ? root : "/usr/share/X11/xkb") + "/rules/evdev.lst");

				std::vector<std::string> result;
				bool inSection = false;
				std::string line;
				while (std::getline(in, line))
				{
					if (line.rfind("! ", 0) == 0)
					{
						inSection = Utils::String::trim(line.substr(2)) == section;
						continue;
					}

					if (!inSection)
						continue;

					std::istringstream fields(line);
					std::string code;
					if (!(fields >> code))
						continue;

					std::string label;
					std::getline(fields, label);
					label = Utils::String::trim(label);

					if (!layout.empty())
					{
						if (label.rfind(layout + ":", 0) != 0)
							continue;
						label = Utils::String::trim(label.substr(layout.size() + 1));
					}

					result.push_back(code + "\t" + (label.empty() ? code : label));   // NOLINT(performance-inefficient-string-concatenation)
				}
				return result;
			}

			std::string statusField(const std::string& name)
			{
				std::string out;
				if (run({ "localectl", "status" }, &out) != 0)
					return "";

				for (auto& line : Detail::lines(out))
				{
					auto colon = line.find(':');
					if (colon != std::string::npos && Utils::String::trim(line.substr(0, colon)) == name)
						return Utils::String::trim(line.substr(colon + 1));
				}
				return "";
			}

			std::string label(const std::string& entry)
			{
				return entry.substr(entry.find('\t') + 1);
			}
		}   // namespace

		std::vector<std::string> layouts()
		{
			auto result = xkbList("layout", "");
			if (result.empty())
			{
				// No xkeyboard-config list: the codes are all there is
				std::string out;
				if (run({ "localectl", "list-x11-keymap-layouts" }, &out) == 0)
					for (auto& code : Detail::lines(out))
						result.push_back(code + "\t" + code);   // NOLINT(performance-inefficient-string-concatenation)
			}

			std::stable_sort(result.begin(), result.end(), [](const std::string& a, const std::string& b)
			    { return Utils::String::toLower(label(a)) < Utils::String::toLower(label(b)); });
			return result;
		}

		std::vector<std::string> variants(const std::string& layout)
		{
			if (layout.empty())
				return {};

			auto result = xkbList("variant", layout);
			if (result.empty())
			{
				std::string out;
				if (run({ "localectl", "list-x11-keymap-variants", layout }, &out) == 0)
					for (auto& code : Detail::lines(out))
						result.push_back(code + "\t" + code);   // NOLINT(performance-inefficient-string-concatenation)
			}
			return result;
		}

		// Several layouts ("fr,us" with variants ",dvorak") keep the first one: the menu offers a single layout
		std::string currentLayout()
		{
			auto value = statusField("X11 Layout");
			return value.substr(0, value.find(','));
		}
		std::string currentVariant()
		{
			auto value = statusField("X11 Variant");
			return value.substr(0, value.find(','));
		}
	}   // namespace Keyboard
}   // namespace OldServices
