// Time zone page of the services: timedatectl lists the zones and the current one, and setting a
// zone needs the polkit authorization of the active local session.
#include "es_rust.h"
#include "system/SystemServices.h"
#include "system/SystemServicesInternal.h"

#include <string>
#include <vector>

namespace SystemServices
{
	namespace TimeZone
	{
		bool isAvailable()
		{
			return hasCommand("timedatectl");
		}

		std::vector<std::string> list()
		{
			std::string out;
			if (run({ "timedatectl", "list-timezones" }, &out) != 0)
				return {};
			return Detail::list(ES_SERVICE_LINES, out);
		}

		std::string current()
		{
			std::string out;
			if (run({ "timedatectl", "show", "--property=Timezone", "--value" }, &out) == 0)
				return Detail::value(ES_SERVICE_FIRST_LINE, out);
			return "";
		}

		bool set(const std::string& zone)
		{
			// Needs polkit authorization (the active local session gets it by default)
			return !zone.empty() && run({ "timedatectl", "set-timezone", zone }) == 0;
		}
	}   // namespace TimeZone
}   // namespace SystemServices
