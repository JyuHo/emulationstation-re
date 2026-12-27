// Audio page of the services: pactl lists the sinks and cards as JSON, the default sink chooses the
// card of the active profile, and a profile id is "card|profile" so that the menu can apply it.
#include "es_rust.h"
#include "system/SystemServices.h"
#include "system/SystemServicesInternal.h"

#include <string>
#include <vector>

namespace SystemServices
{
	namespace Audio
	{
		namespace
		{
			constexpr char PROFILE_SEPARATOR = '|';

			// "what" is sinks or cards. Empty when there is no answer
			std::string list(const char* what)
			{
				std::string out;
				return run({ "pactl", "--format=json", "list", what }, &out) == 0 ? out : "";
			}

			// The card of the sink that plays now: pactl gives the name of the sink, and the list of the sinks
			// says which card each one belongs to. Empty when it is not known.
			std::string defaultSinkCard()
			{
				std::string sink;
				if (run({ "pactl", "get-default-sink" }, &sink) != 0)
					return "";
				return Detail::value(ES_SERVICE_SOUND_CARD, list("sinks"), Detail::value(ES_SERVICE_FIRST_LINE, sink));
			}

			// The menus start with the choice of the server
			std::vector<std::string> choices(EsServiceList what, const std::string& answer)
			{
				std::vector<std::string> result = Detail::list(what, answer);
				result.insert(result.begin(), "auto\tAuto");
				return result;
			}
		}   // namespace

		bool isAvailable()
		{
			return hasCommand("pactl");
		}

		std::vector<std::string> outputs()
		{
			return choices(ES_SERVICE_SOUND_OUTPUTS, list("sinks"));
		}

		std::string currentOutput()
		{
			std::string out;
			if (run({ "pactl", "get-default-sink" }, &out) != 0)
				return "";
			return Detail::value(ES_SERVICE_FIRST_LINE, out);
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
			return choices(ES_SERVICE_SOUND_PROFILES, list("cards"));
		}

		// The profile of the card that plays now, or of the first one that has a profile
		std::string currentProfile()
		{
			const std::string card = defaultSinkCard();
			return Detail::value(ES_SERVICE_SOUND_PROFILE, list("cards"), card);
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
