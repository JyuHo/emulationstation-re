#include "updates/SelfUpdater.h"

#include "HttpReq.h"
#include "Log.h"
#include "updates/UpdateChannel.h"

std::optional<selfupdate::Release> SelfUpdater::fetchLatest(std::string* error)
{
	auto url = selfupdate::latestUrl(error);
	if (url.empty())
		return std::nullopt;

	HttpReq request(url);
	if (!request.wait())
	{
		LOG(LogError) << "Updates: cannot download " << url << ": " << request.getErrorMsg();
		if (error)
			*error = request.getErrorMsg();
		return std::nullopt;
	}

	std::string why;
	auto release = selfupdate::parseRelease(request.getContent(), &why);
	if (!release)
	{
		LOG(LogError) << "Updates: " << url << " is not usable: " << why;
		if (error)
			*error = why;
	}
	return release;
}
