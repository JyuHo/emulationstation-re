// Audio page of the services: pactl lists the sinks and cards as JSON, the default sink chooses the
// card of the active profile, and a profile id is "card|profile" so that the menu can apply it.
#include "system/SystemServices.h"
#include "system/SystemServicesInternal.h"

#include <rapidjson/document.h>

#include <string>
#include <vector>

namespace SystemServices
{
	namespace Audio
	{
		namespace
		{
			constexpr char PROFILE_SEPARATOR = '|';

			bool listJson(const char* what, rapidjson::Document& doc)
			{
				std::string out;
				return run({ "pactl", "--format=json", "list", what }, &out) == 0 && Detail::parseJson(out, doc);
			}

			std::string defaultSinkCard()
			{
				std::string sink;
				if (run({ "pactl", "get-default-sink" }, &sink) != 0)
					return "";
				sink = Detail::firstLine(sink);

				rapidjson::Document sinks;
				if (!listJson("sinks", sinks))
					return "";

				for (auto& s : sinks.GetArray())
				{
					if (Detail::jsonString(s, "name") != sink)
						continue;

					auto props = s.FindMember("properties");
					if (props != s.MemberEnd())
						return Detail::jsonString(props->value, "device.name");
				}
				return "";
			}
		}   // namespace

		bool isAvailable()
		{
			return hasCommand("pactl");
		}

		std::vector<std::string> outputs()
		{
			std::vector<std::string> result = { "auto\tAuto" };

			rapidjson::Document sinks;
			if (!listJson("sinks", sinks))
				return result;

			for (auto& sink : sinks.GetArray())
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

		bool setOutput(const std::string& id)
		{
			if (id.empty() || id == "auto")
				return true;
			return run({ "pactl", "set-default-sink", id }) == 0;
		}

		// A card lists its profiles with an "available" flag; a profile the hardware cannot use right
		// now is hidden, and the id keeps the card name so that applying one later is unambiguous.
		std::vector<std::string> profiles()
		{
			std::vector<std::string> result = { "auto\tAuto" };

			rapidjson::Document cards;
			if (!listJson("cards", cards))
				return result;

			for (auto& card : cards.GetArray())
			{
				auto cardName = Detail::jsonString(card, "name");
				std::string cardLabel = cardName;
				auto props = card.FindMember("properties");
				if (props != card.MemberEnd() && !Detail::jsonString(props->value, "device.description").empty())
					cardLabel = Detail::jsonString(props->value, "device.description");

				auto profilesIt = card.FindMember("profiles");
				if (cardName.empty() || profilesIt == card.MemberEnd() || !profilesIt->value.IsObject())
					continue;

				for (auto& profile : profilesIt->value.GetObject())
				{
					auto available = profile.value.FindMember("available");
					if (available != profile.value.MemberEnd() && available->value.IsBool() && !available->value.GetBool())
						continue;

					std::string profileName = profile.name.GetString();
					auto description = Detail::jsonString(profile.value, "description");
					result.push_back(cardName + PROFILE_SEPARATOR + profileName + "\t" + cardLabel + " - " + (description.empty() ? profileName : description));   // NOLINT(performance-inefficient-string-concatenation)
				}
			}
			return result;
		}

		std::string currentProfile()
		{
			auto cardName = defaultSinkCard();

			rapidjson::Document cards;
			if (!listJson("cards", cards))
				return "";

			for (auto& card : cards.GetArray())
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

		bool setProfile(const std::string& id)
		{
			auto separator = id.find(PROFILE_SEPARATOR);
			if (id == "auto" || separator == std::string::npos)
				return true;
			return run({ "pactl", "set-card-profile", id.substr(0, separator), id.substr(separator + 1) }) == 0;
		}
	}   // namespace Audio
}   // namespace SystemServices
