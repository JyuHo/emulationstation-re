// The games of an answer of ScreenScraper. It is read and turned into results in Rust:
// rust/es-utils/src/screen_scraper.rs
#include "es_rust.h"
#include "scrapers/ScreenScraper.h"
#include "scrapers/ScraperDate.h"

#include "FileData.h"
#include "Genres.h"
#include "LangParser.h"
#include "Log.h"
#include "MameNames.h"
#include "PlatformId.h"
#include "Settings.h"
#include "LocaleES.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"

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
		const std::vector<uint8_t>& mediaIds;
		const std::string& arcadeFullName;
		std::vector<ScraperSearchResult>& results;
	};

	void addMedia(void* out, uint8_t id, EsText source) noexcept
	{
		static_cast<std::vector<Media>*>(out)->push_back({ static_cast<MetaDataId>(id), text(source) });
	}

	std::vector<Media> wantedMedias()
	{
		Settings& settings = *Settings::getInstance();
		const std::string image = settings.getString("ScrapperImageSrc");
		const std::string thumbnail = settings.getString("ScrapperThumbSrc");
		const std::string logo = settings.getString("ScrapperLogoSrc");
		const EsScreenScraperMediaSettings choices = {
			view(image),
			view(thumbnail),
			view(logo),
			settings.getBool("ScrapeVideos"),
			settings.getBool("ScrapeFanart"),
			settings.getBool("ScrapeBoxBack"),
			settings.getBool("ScrapeManual"),
			settings.getBool("ScrapeMap"),
			settings.getBool("ScrapeTitleShot"),
			settings.getBool("ScrapeBezel"),
		};
		std::vector<Media> medias;
		es_screen_scraper_medias(&choices, &medias, addMedia);
		return medias;
	}

	void addField(void* out, uint8_t id, EsText value) noexcept
	{
		static_cast<ScraperSearchResult*>(out)->mdl.set(static_cast<MetaDataId>(id), text(value));
	}

	void addResultMedia(void* out, uint8_t id, EsText url, EsText extension) noexcept
	{
		ScraperSearchResult& result = *static_cast<ScraperSearchResult*>(out);
		result.urls[static_cast<MetaDataId>(id)] = ScraperSearchItem(text(url), text(extension));
	}

	void setP2k(void* out, EsText value) noexcept
	{
		static_cast<ScraperSearchResult*>(out)->p2k = text(value);
	}

	void addGame(void* out, const EsScreenScraperGame* game) noexcept
	{
		const Answer& answer = *static_cast<const Answer*>(out);
		ScraperSearchResult result("ScreenScraper");
		const EsScreenScraperResultSettings settings = {
			Settings::getInstance()->getBool("ScrapeRatings"),
			Settings::getInstance()->getBool("ScrapePadToKey"),
		};
		const EsScraperDateHost dateHost = scraperDateHost();
		es_screen_scraper_result(game, answer.mediaIds.data(), answer.mediaIds.size(), &settings, view(answer.arcadeFullName), Genres::names(), &dateHost, &result, addField, addResultMedia, setP2k);
		answer.results.push_back(result);
	}
}   // namespace

bool ScreenScraperRequest::process(const std::string& response, std::vector<ScraperSearchResult>& results)
{
	switch (es_screen_scraper_response_kind(view(response)))
	{
	case EsScreenScraperResponseKind::Empty:
		return false;
	case EsScreenScraperResponseKind::Html:
		setError(Utils::String::removeHtmlTags(response));
		return false;
	case EsScreenScraperResponseKind::Content:
		break;
	}

	const std::vector<Media> medias = wantedMedias();
	std::vector<uint8_t> mediaIds;
	mediaIds.reserve(medias.size());
	std::vector<EsText> sources;
	sources.reserve(medias.size());
	for (const Media& media : medias)
	{
		mediaIds.push_back(static_cast<uint8_t>(media.id));
		sources.push_back(view(media.source));
	}

	LangInfo info = LangInfo::parse(mFileName, nullptr);
	const std::string languages = info.getLanguageString();
	const std::string locale = EsLocale::language();
	const std::string region = Settings::getInstance()->getString("ScraperRegion");
	const EsScreenScraperSearch search = { view(languages), view(info.region), view(locale), view(region), { sources.data(), sources.size() }, Genres::names(), Settings::getInstance()->getBool("FastScrap") };

	std::string arcadeFullName;
	if (mIsArcade)
		arcadeFullName = MameNames::getInstance()->getRealName(Utils::FileSystem::getStem(mFileName));

	Answer answer = { mediaIds, arcadeFullName, results };
	std::string error;
	const uint8_t status = es_screen_scraper_games(view(response), &search, &answer, addGame, &error, Utils::RustText::append);
	if (status != 0)
		LOG(LogWarning) << "ScreenScraperRequest - Error parsing XML." << std::endl
		                << error;

	// Without XML, the game is only not known. But if the requests are too many, this one has to be made again
	return status != 2;
}

#endif
