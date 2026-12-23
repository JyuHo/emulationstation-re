// Audio page of the services: pactl lists the sinks and cards as JSON, the default sink chooses the
// card of the active profile, and a profile id is "card|profile" so that the menu can apply it.
#include "system/SystemServices.h"
#include "system/SystemServicesInternal.h"
#include "utils/JsonMember.h"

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

			// "what" is sinks or cards: the answer is an array, with one object for each of them
			bool listJson(const char* what, rapidjson::Document& doc)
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

				rapidjson::Document sinks;
				if (!listJson("sinks", sinks))
					return "";

				for (auto& s : sinks.GetArray())
				{
					if (Detail::jsonString(s, "name") != sink)
						continue;

					return Detail::jsonString(Utils::Json::member(s, "properties"), "device.name");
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
				auto description = Detail::jsonString(Utils::Json::member(card, "properties"), "device.description");
				if (!description.empty())
					cardLabel = description;

				if (cardName.empty())
					continue;

				for (auto& profile : Utils::Json::object(Utils::Json::member(card, "profiles")).GetObject())
				{
					if (Utils::Json::member(profile.value, "available").IsFalse())
						continue;

					std::string profileName = profile.name.GetString();
					auto description = Detail::jsonString(profile.value, "description");
					result.push_back(cardName + PROFILE_SEPARATOR + profileName + "\t" + cardLabel + " - " + (description.empty() ? profileName : description));   // NOLINT(performance-inefficient-string-concatenation)
				}
			}
			return result;
		}

		// The profile of the card that plays now, or of the first one that has a profile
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
