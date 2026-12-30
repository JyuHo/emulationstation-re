// Media of the HfsDB scraper: the addresses of the kinds that the settings enable.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBInternal.h"

#include "Settings.h"
#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::text;
using Utils::RustText::view;

namespace HfsDBDetail
{
	namespace
	{
		void addMedia(void* out, uint8_t id, EsText url, EsText format) noexcept
		{
			ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
			result.urls[static_cast<MetaDataId>(id)] = ScraperSearchItem(text(url), text(format));
		}
	}   // namespace

	void applyMediaUrls(const HfsDB::Game& game, ScraperSearchResult& result)
	{
		auto settings = Settings::getInstance();
		const std::string imageSource = settings->getString("ScrapperImageSrc");
		const std::string thumbSource = settings->getString("ScrapperThumbSrc");
		const std::string logoSource = settings->getString("ScrapperLogoSrc");
		const EsHfsDbMediaSettings values = {
			view(imageSource),
			view(thumbSource),
			view(logoSource),
			settings->getBool("ScrapeTitleShot"),
			settings->getBool("ScrapeVideos"),
			settings->getBool("ScrapeManual"),
			settings->getBool("ScrapeFanart"),
			settings->getBool("ScrapeBoxBack"),
		};
		std::array<EsText, 10> medias;
		for (size_t i = 0; i < medias.size(); ++i)
			medias[i] = view(game.medias[i]);
		es_hfs_db_result_media(medias.data(), medias.size(), &values, &result, addMedia);
	}
}   // namespace HfsDBDetail

#endif
