// Shared by the Steam and the SteamGridDB scrapers: the game a file stands for, and the media tags
// its pictures go to.
#include "scrapers/SteamScraperCommon.h"

#include "FileData.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
#include "es_rust.h"
#include "scrapers/SteamStoreData.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	uint32_t launcherAppId(const std::string& path)
	{
		const std::string extension = Utils::FileSystem::getExtension(path);
		if (!es_steam_launcher_supported(view(extension)))
			return 0;

		std::string content;
		if (Utils::FileSystem::isRegularFile(path) && static_cast<uint64_t>(Utils::FileSystem::getFileSize(path)) <= es_steam_launcher_max_size())
			content = Utils::FileSystem::readAllText(path);

		return es_steam_launcher_app_id(view(extension), view(Utils::FileSystem::getStem(path)), view(content));
	}

	void addArtworkPicture(void* out, uint8_t id, EsText url, EsText format) noexcept
	{
		ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
		result.urls[static_cast<MetaDataId>(id)] = ScraperSearchItem(text(url), text(format));
	}
}   // namespace

bool SteamScraperCommon::isSupportedPlatform(SystemData* system)
{
	return es_steam_supports_platform(system->hasPlatformId(PlatformIds::PC), system->hasPlatformId(PlatformIds::MOONLIGHT));
}

SteamScraperCommon::Query SteamScraperCommon::query(const ScraperSearchParams& params)
{
	uint32_t appId = 0;
	std::string stem;
	std::string gameName;
	if (params.nameOverride.empty())
	{
		const std::string path = params.game->getPath();
		stem = Utils::FileSystem::getStem(path);
		appId = launcherAppId(path);
		if (appId != 0)
			gameName = params.game->getName();
	}

	uint32_t outAppId = 0;
	std::string title;
	es_steam_query(view(params.nameOverride), view(stem), view(gameName), appId, &outAppId, &title, Utils::RustText::append);

	Query query;
	query.appId = outAppId;
	query.title = title;
	return query;
}

void SteamScraperCommon::addArtwork(ScraperSearchResult& result, const Artwork& artwork)
{
	auto settings = Settings::getInstance();
	const std::string imageSource = settings->getString("ScrapperImageSrc");
	const std::string boxSource = settings->getString("ScrapperThumbSrc");
	const std::string logoSource = settings->getString("ScrapperLogoSrc");
	const EsSteamArtwork values = { view(artwork.screenshot), view(artwork.box), view(artwork.logo), view(artwork.fanart) };
	const EsSteamArtworkSettings choices = { view(imageSource), view(boxSource), view(logoSource), settings->getBool("ScrapeFanart") };
	es_steam_artwork(&values, &choices, &result, addArtworkPicture);
}
