// The games of an answer of ScreenScraper. It is read in Rust: rust/es-utils/src/screen_scraper.rs
#include "scrapers/ScreenScraper.h"

#include "FileData.h"
#include "Genres.h"
#include "LangParser.h"
#include "Log.h"
#include "MameNames.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemConf.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"

#include <sstream>

#if defined(SCREENSCRAPER_DEV_LOGIN)

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	struct Media
	{
		MetaDataId id;
		std::string source;   // its name in the settings
	};

	struct Answer
	{
		const std::vector<Media>& medias;
		std::vector<ScraperSearchResult>& results;
	};

	std::vector<Media> wantedMedias()
	{
		Settings& settings = *Settings::getInstance();
		const std::string image = settings.getString("ScrapperImageSrc");
		const std::string thumbnail = settings.getString("ScrapperThumbSrc");
		const std::string logo = settings.getString("ScrapperLogoSrc");

		std::vector<Media> medias = { { MetaDataId::Image, image } };
		if (!thumbnail.empty() && thumbnail != image)
			medias.push_back({ MetaDataId::Thumbnail, thumbnail });
		if (!logo.empty())
			medias.push_back({ MetaDataId::Marquee, logo });

		struct Choice
		{
			const char* setting;
			MetaDataId id;
			const char* source;
		};
		static constexpr Choice CHOICES[] = {
			{ "ScrapeVideos", MetaDataId::Video, "video" },
			{ "ScrapeFanart", MetaDataId::FanArt, "fanart" },
			{ "ScrapeBoxBack", MetaDataId::BoxBack, "box-2D-back" },
			{ "ScrapeManual", MetaDataId::Manual, "manuel" },
			{ "ScrapeMap", MetaDataId::Map, "maps" },
			{ "ScrapeTitleShot", MetaDataId::TitleShot, "sstitle" },
			{ "ScrapeBezel", MetaDataId::Bezel, "bezel-16-9" },
		};
		for (const Choice& choice : CHOICES)
			if (settings.getBool(choice.setting))
				medias.push_back({ choice.id, choice.source });
		return medias;
	}

	void setIfKnown(MetaDataList& mdl, MetaDataId id, EsText value)
	{
		if (value.length > 0)
			mdl.set(id, text(value));
	}

	// The note goes up to 20, and the rating up to 1
	std::string ratingOf(const EsScreenScraperGame& game)
	{
		if (!Settings::getInstance()->getBool("ScrapeRatings") || !game.hasNote)
			return "-1";

		std::stringstream rating;
		rating << game.note / 20.0f;
		return rating.str();
	}

	void setGenre(MetaDataList& mdl, const EsScreenScraperGame& game)
	{
		setIfKnown(mdl, MetaDataId::Genre, game.genre);
		if (game.genreIds.length > 0)
			mdl.set(MetaDataId::GenreIds, text(game.genreIds));
		else
			Genres::convertGenreToGenreIds(&mdl);

		if (game.forAdults)
			mdl.set(MetaDataId::KidGame, "false");
	}

	void addGame(void* out, const EsScreenScraperGame* game) noexcept
	{
		const Answer& answer = *static_cast<const Answer*>(out);
		ScraperSearchResult result("ScreenScraper");

		result.mdl.set(MetaDataId::ScraperId, text(game->id));
		result.mdl.set(MetaDataId::Name, text(game->name));
		result.mdl.set(MetaDataId::Players, text(game->players));
		result.mdl.set(MetaDataId::Rating, ratingOf(*game));
		setIfKnown(result.mdl, MetaDataId::Desc, game->description);
		setIfKnown(result.mdl, MetaDataId::Family, game->family);
		setIfKnown(result.mdl, MetaDataId::Developer, game->developer);
		setIfKnown(result.mdl, MetaDataId::Publisher, game->publisher);
		setGenre(result.mdl, *game);

		// The date is YYYY-MM-DD, or only the year
		const std::string date = text(game->releaseDate);
		if (!date.empty())
			result.mdl.set(MetaDataId::ReleaseDate, Utils::Time::DateTime(Utils::Time::stringToTime(date, date.length() > 4 ? "%Y-%m-%d" : "%Y")));

		const auto arcadeSystem = PlatformIds::ArcadeSystems.find(game->system);
		if (game->system >= 0 && arcadeSystem != PlatformIds::ArcadeSystems.cend())
			result.mdl.set(MetaDataId::ArcadeSystemName, arcadeSystem->second.first);

		if (Settings::getInstance()->getBool("ScrapePadToKey"))
			result.p2k = text(game->keys);

		for (size_t i = 0; i < game->medias.count; ++i)
		{
			const EsScreenScraperMedia& media = game->medias.items[i];
			result.urls[answer.medias[media.source].id] = ScraperSearchItem(text(media.url), text(media.extension));
		}
		answer.results.push_back(result);
	}

	// Arcade versions share a ScreenScraper name: append the suffix of the arcaderoms.xml name, "(World, rev 2)"
	void appendArcadeVersion(MetaDataList& mdl, const std::string& fileName)
	{
		std::string fullName = MameNames::getInstance()->getRealName(Utils::FileSystem::getStem(fileName));
		auto pos = fullName.find('(');
		if (pos != std::string::npos && mdl.getName().find('(') == std::string::npos)
			mdl.set(MetaDataId::Name, mdl.getName() + " " + fullName.substr(pos));
	}
}   // namespace

bool ScreenScraperRequest::process(const std::string& response, std::vector<ScraperSearchResult>& results)
{
	if (response.empty())
		return false;

	if (response.starts_with("<html"))
	{
		setError(Utils::String::removeHtmlTags(response));
		return false;
	}

	const std::vector<Media> medias = wantedMedias();
	std::vector<EsText> sources;
	for (const Media& media : medias)
		sources.push_back(view(media.source));

	LangInfo info = LangInfo::parse(mFileName, nullptr);
	const std::string languages = info.getLanguageString();
	const std::string locale = SystemConf::getInstance()->get("system.language");
	const std::string region = Settings::getInstance()->getString("ScraperRegion");
	const EsScreenScraperSearch search = { view(languages), view(info.region), view(locale), view(region), { sources.data(), sources.size() }, Genres::names(), Settings::getInstance()->getBool("FastScrap") };

	const size_t count = results.size();
	Answer answer = { medias, results };
	std::string error;
	const uint8_t status = es_screen_scraper_games(view(response), &search, &answer, addGame, &error, Utils::RustText::append);
	if (status != 0)
		LOG(LogWarning) << "ScreenScraperRequest - Error parsing XML." << std::endl
		                << error;

	if (mIsArcade)
		for (size_t i = count; i < results.size(); ++i)
			appendArcadeVersion(results[i].mdl, mFileName);

	// Without XML, the game is only not known. But if the requests are too many, this one has to be made again
	return status != 2;
}

#endif
