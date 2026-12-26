#include "updates/UpdateChannel.h"

// The stable channel has a fixed address, which is not the GitHub API and so has no rate limit. The
// beta channel asks the API for the list of releases first.

#include "HttpReq.h"
#include "Log.h"
#include "Settings.h"
#include "updates/ReleaseList.h"
#include "utils/StringUtil.h"

#ifndef ES_RELEASES_URL
#define ES_RELEASES_URL "https://github.com/JyuHo/emulationstation-re/releases"
#endif

namespace selfupdate
{
	namespace
	{
		// The tag of the newest version, pre-releases included
		std::string readNewestTag(std::string* error)
		{
			auto list = Utils::String::replace(ES_RELEASES_URL, "https://github.com/", "https://api.github.com/repos/");
			list.append("?per_page=100");

			HttpReq request(list);
			const bool isRead = request.wait();
			auto tag = isRead ? newestTag(request.getContent()) : std::string();
			if (tag.empty())
			{
				const std::string why = isRead ? "no version in the list of releases" : request.getErrorMsg();
				LOG(LogError) << "Updates: " << list << " is not usable: " << why;
				if (error)
					*error = why;
			}
			return tag;
		}
	}   // namespace

	std::string channel()
	{
		return Settings::getInstance()->getString("UpdateChannel") == "beta" ? "beta" : "stable";
	}

	// Built with append(): GCC 14 at -O2 reports a false -Warray-bounds on string + literal here
	std::string latestUrl(std::string* error)
	{
		std::string url(ES_RELEASES_URL);
		if (channel() == "stable")
			return url.append("/latest/download/latest.json");

		const auto tag = readNewestTag(error);
		return tag.empty() ? tag : url.append("/download/").append(tag).append("/latest.json");
	}
}   // namespace selfupdate
