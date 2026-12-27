#include "updates/SelfUpdater.h"

#include "services/WebRequests.h"
#include "updates/UpdateChannel.h"

#ifndef ES_RELEASES_URL
#define ES_RELEASES_URL "https://github.com/JyuHo/emulationstation-re/releases"
#endif

std::optional<selfupdate::Release> SelfUpdater::fetchLatest(std::string* error)
{
	return selfupdate::findRelease(webRequests(), ES_RELEASES_URL, selfupdate::channel() == "beta", error);
}
