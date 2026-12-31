#include "scrapers/GamesDBJSONScraperResources.h"

#ifdef GAMESDB_APIKEY

#include "Log.h"
#include "Paths.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "scrapers/ScraperKeys.h"
#include "utils/FileSystemUtil.h"

#include <chrono>
#include <thread>

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	constexpr int MAX_WAIT_MS = 90000;
	constexpr int POLL_TIME_MS = 500;
	constexpr int MAX_WAIT_ITER = MAX_WAIT_MS / POLL_TIME_MS;

	std::string resourcesDir()
	{
		std::string dir;
		es_games_db_resources_dir(view(Paths::getCachePath()), &dir, append);
		return dir;
	}
}   // namespace

std::string TheGamesDBJSONRequestResources::getApiKey() const
{
	return ScraperKeys::gamesDBAPIKey();
}

void TheGamesDBJSONRequestResources::prepare()
{
	if (names.isComplete())
		return;

	for (Resource& resource : mResources)
		if (!loadFile(resource) && !resource.request)
		{
			std::string url;
			es_games_db_resource_url(view(resource.endpoint), view(getApiKey()), &url, append);
			resource.request = std::make_unique<HttpReq>(url);
		}
}

void TheGamesDBJSONRequestResources::ensureResources()
{
	if (names.isComplete())
		return;

	for (int i = 0; i < MAX_WAIT_ITER; ++i)
	{
		bool isWaiting = false;
		for (Resource& resource : mResources)
		{
			if (resource.request && saveResource(resource))
				resource.request.reset();

			isWaiting = isWaiting || resource.request;
		}

		if (!isWaiting)
			return;

		std::this_thread::sleep_for(std::chrono::milliseconds(POLL_TIME_MS));
	}

	LOG(LogError) << "Timed out while waiting for resources\n";
}

// False while the answer is not there
bool TheGamesDBJSONRequestResources::saveResource(const Resource& resource)
{
	HttpReq& request = *resource.request;
	const auto status = request.status();
	if (status == HttpReq::REQ_IN_PROGRESS)
		return false;

	if (status != HttpReq::REQ_SUCCESS)
	{
		LOG(LogError) << "Resource request for " << resource.file << " failed:\n\t" << request.getErrorMsg();
		return true;
	}

	const std::string content = request.getContent();
	std::string error;
	if (!names.read(resource.kind, content, error))
	{
		LOG(LogError) << "TheGamesDBJSONRequest - Wrong answer for " << resource.file << ":\n\t" << error;
		return true;
	}

	if (!Utils::FileSystem::exists(resourcesDir()))
		Utils::FileSystem::createDirectory(resourcesDir());

	Utils::FileSystem::writeAllText(resourcesDir() + "/" + resource.file, content);
	return true;
}

bool TheGamesDBJSONRequestResources::loadFile(const Resource& resource)
{
	const std::string path = resourcesDir() + "/" + resource.file;
	if (!Utils::FileSystem::exists(path))
		return false;

	std::string error;
	if (names.read(resource.kind, Utils::FileSystem::readAllText(path), error))
		return true;

	LOG(LogError) << "TheGamesDBJSONRequest - Cannot use " << path << ":\n\t" << error;
	return false;
}

#endif
