// Shared by the Steam and the SteamGridDB scrapers: the game a file stands for, and the media tags
// its pictures go to.
#include "scrapers/SteamScraperCommon.h"

#include "FileData.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
#include "scrapers/SteamStoreData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

namespace
{
	const unsigned long long MAX_LAUNCHER_SIZE = 16384;

	uint32_t launcherAppId(const std::string& path)
	{
		const std::string extension = Utils::String::toLower(Utils::FileSystem::getExtension(path));
		if (extension != ".steam" && extension != ".url" && extension != ".desktop" && extension != ".sh")
			return 0;

		std::string content;
		if (Utils::FileSystem::isRegularFile(path) && Utils::FileSystem::getFileSize(path) <= MAX_LAUNCHER_SIZE)
			content = Utils::FileSystem::readAllText(path);

		// only a .steam file is named after its app: "2048.sh" is a game called 2048
		return SteamStore::appIdFromLauncher(extension == ".steam" ? Utils::FileSystem::getStem(path) : "", content);
	}

	std::string mediaUrl(const SteamScraperCommon::Artwork& artwork, const std::string& source)
	{
		if (source == "ss")
			return artwork.screenshot;

		if (source == "box-2D")
			return artwork.box;

		return source == "fanart" ? artwork.fanart : "";
	}

	void addPicture(ScraperSearchResult& result, MetaDataId id, const std::string& url)
	{
		if (url.empty())
			return;

		// the URLs may end with "?t=<date>", which is not part of the extension
		const std::string path = url.substr(0, url.find('?'));
		result.urls[id] = ScraperSearchItem(url, Utils::String::toLower(Utils::FileSystem::getExtension(path)));
	}
}   // namespace

bool SteamScraperCommon::isSupportedPlatform(SystemData* system)
{
	return system->hasPlatformId(PlatformIds::PC) || system->hasPlatformId(PlatformIds::MOONLIGHT);
}

SteamScraperCommon::Query SteamScraperCommon::query(const ScraperSearchParams& params)
{
	Query query;
	query.title = params.nameOverride;
	if (query.title.empty())
	{
		const std::string path = params.game->getPath();
		query.title = Utils::String::removeParenthesis(Utils::FileSystem::getStem(path));

		query.appId = launcherAppId(path);
		if (query.appId != 0)
		{
			query.title = params.game->getName();
			if (query.title == Utils::FileSystem::getStem(path))   // no name yet, only the app id
				query.title.clear();
		}
	}

	query.title = Utils::String::trim(Utils::String::replace(query.title, "_", " "));
	return query;
}

void SteamScraperCommon::addArtwork(ScraperSearchResult& result, const Artwork& artwork)
{
	auto settings = Settings::getInstance();
	const std::string imageSource = settings->getString("ScrapperImageSrc");
	const std::string boxSource = settings->getString("ScrapperThumbSrc");

	addPicture(result, MetaDataId::Image, mediaUrl(artwork, imageSource));

	if (boxSource != imageSource)
		addPicture(result, MetaDataId::Thumbnail, mediaUrl(artwork, boxSource));

	if (!settings->getString("ScrapperLogoSrc").empty())
		addPicture(result, MetaDataId::Marquee, artwork.logo);

	if (settings->getBool("ScrapeFanart"))
		addPicture(result, MetaDataId::FanArt, artwork.fanart);
}
