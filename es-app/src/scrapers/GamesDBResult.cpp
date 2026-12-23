#include "scrapers/GamesDBResult.h"

#include "Genres.h"
#include "MetaData.h"
#include "Settings.h"
#include "utils/TimeUtil.h"

namespace
{
	std::string mediaType(const std::string& imageSource)
	{
		if (imageSource == "ss" || imageSource == "mixrbv2" || imageSource == "mixrbv1" || imageSource == "mixrbv")
			return "screenshot";
		if (imageSource == "sstitle")
			return "titlescreen";
		if (imageSource == "box-2D" || imageSource == "box-3D")
			return "boxart";
		if (imageSource == "wheel" || imageSource == "marquee" || imageSource == "wheel-hd")
			return "clearlogo";

		return imageSource;
	}

	std::string findMedia(const GamesDB::Medias& medias, const std::string& imageSource)
	{
		auto it = medias.find(mediaType(imageSource));
		return it == medias.cend() ? "" : it->second;
	}

	void applyGameMediaUrls(ScraperSearchResult& result, const GamesDB::Medias& medias)
	{
		auto art = findMedia(medias, Settings::getInstance()->getString("ScrapperImageSrc"));
		if (!art.empty())
			result.urls[MetaDataId::Image] = ScraperSearchItem(art);

		if (!Settings::getInstance()->getString("ScrapperThumbSrc").empty() && Settings::getInstance()->getString("ScrapperThumbSrc") != Settings::getInstance()->getString("ScrapperImageSrc"))
		{
			auto art = findMedia(medias, Settings::getInstance()->getString("ScrapperThumbSrc"));
			if (!art.empty())
				result.urls[MetaDataId::Thumbnail] = ScraperSearchItem(art);
		}

		if (!Settings::getInstance()->getString("ScrapperLogoSrc").empty())
		{
			auto art = findMedia(medias, Settings::getInstance()->getString("ScrapperLogoSrc"));
			if (!art.empty())
				result.urls[MetaDataId::Marquee] = ScraperSearchItem(art);
		}

		if (Settings::getInstance()->getBool("ScrapeTitleShot"))
		{
			auto art = findMedia(medias, "sstitle");
			if (!art.empty())
				result.urls[MetaDataId::TitleShot] = ScraperSearchItem(art);
		}

		if (Settings::getInstance()->getBool("ScrapeFanart"))
		{
			auto art = findMedia(medias, "fanart");
			if (!art.empty())
				result.urls[MetaDataId::FanArt] = ScraperSearchItem(art);
		}

		if (Settings::getInstance()->getBool("ScrapeBoxBack"))
		{
			auto art = findMedia(medias, "box-2D-back");
			if (!art.empty())
				result.urls[MetaDataId::BoxBack] = ScraperSearchItem(art);
		}
	}
}   // namespace

ScraperSearchResult GamesDB::toResult(const Game& game, const Medias& medias)
{
	ScraperSearchResult result("TheGamesDB");
	result.mdl.set(MetaDataId::Name, game.name);
	result.mdl.set(MetaDataId::Desc, game.description);
	if (!game.releaseDate.empty())
		result.mdl.set(MetaDataId::ReleaseDate, Utils::Time::DateTime(Utils::Time::stringToTime(game.releaseDate, "%Y-%m-%d")));

	result.mdl.set(MetaDataId::Developer, game.developer);
	result.mdl.set(MetaDataId::Publisher, game.publisher);
	if (!game.genre.empty())
	{
		result.mdl.set(MetaDataId::Genre, game.genre);
		Genres::convertGenreToGenreIds(&result.mdl);
	}

	result.mdl.set(MetaDataId::Players, game.players);
	result.mdl.set(MetaDataId::Rating, "-1");
	applyGameMediaUrls(result, medias);
	return result;
}
