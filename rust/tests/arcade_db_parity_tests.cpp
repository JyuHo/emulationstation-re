// Compares what the scraper of ArcadeDB reads in Rust with the C++ code it replaced (reference/), on made-up answers.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/ArcadeDB.h"
#include "reference/Genres.h"
#include "reference/OldArcadeDBRules.h"
#include "scrapers/ArcadeDBData.h"
#include "utils/RustText.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <random>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	bool oneIn(size_t count)
	{
		return generator() % count == 0;
	}

	// Half of the answers have wrong parts
	bool hasErrors = false;

	// The value of a field: a right one most of the time
	std::string field(const char* name, const std::string& value)
	{
		if (hasErrors && oneIn(25))
			return "";
		return std::string("\"") + name + "\":" + (hasErrors && oneIn(40) ? pick({ "null", "7", "\"x\"", "[]", "{}", "[null]", "[{}]", "true", "-1", "1.5", "5000000000" }) : value) + ",";
	}

	std::string object(std::string fields)
	{
		return "{" + fields + "\"end\":0}";
	}

	std::string quoted(const std::string& text)
	{
		return "\"" + text + "\"";
	}

	template <typename Item>
	std::string list(size_t most, const Item& item)
	{
		std::string text;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			text += (text.empty() ? "" : ",") + item();
		return "[" + text + "]";
	}

	std::string damaged(std::string text)
	{
		if (hasErrors && oneIn(30))
			text.erase(generator() % text.size(), 1);
		return text;
	}

	std::string randomGame()
	{
		std::string fields = field("title", quoted(pick({ "Street Fighter II", "\\u00c9t\\u00e9", "" }))) + field("players", pick({ "1", "2", "4", "\"2\"", "null" }));
		for (const char* name : { "short_title", "history", "year", "manufacturer", "genre" })
			if (!oneIn(3))
				fields += field(name, quoted(pick({ "1991", "Text.\\r\\nMore.", "", "\\u30ab" })));
		for (const char* name : { "url_image_ingame", "url_image_title", "url_image_flyer", "url_image_marquee", "url_video_shortplay", "url_video_shortplay_hd" })
			if (!oneIn(3))
				fields += field(name, oneIn(5) ? "\"\"" : quoted("https://adb/" + std::to_string(generator() % 1000)));
		return object(fields);
	}

	std::string describe(const ArcadeDB::Game& game)
	{
		std::string text;
		for (const std::string& part : { game.name, game.description, game.year, game.manufacturer, game.genre, game.players })
			text += part + "|";
		return text;
	}

	const std::vector<std::string> SOURCES = { "ss", "mixrbv", "mixrbv1", "mixrbv2", "sstitle", "box-2D", "box-3D", "wheel", "wheel-hd", "marquee", "video", "", "other" };

	struct Counts
	{
		size_t games = 0;
		size_t medias = 0;
		size_t stopped = 0;
	};

	void compareGames(Counts& counts)
	{
		const std::string page = damaged(object(field("release", pick({ "4", "4", "5", "3" })) + field("result", list(3, randomGame))));
		const bool prefersShortNames = oneIn(2);
		std::string error;
		const bool isRight = ArcadeDB::checkGames(page, error) == ArcadeDB::Answer::Right;
		const auto games = isRight ? ArcadeDB::parseGames(page, prefersShortNames) : std::vector<ArcadeDB::Game>();

		const auto old = OldArcadeDB::process(page, prefersShortNames, SOURCES);
		CHECK(games.size() == old.size(), page);
		for (size_t i = 0; i < games.size() && i < old.size(); ++i)
		{
			CHECK(describe(games[i]) == describe(old[i].game), page);
			++counts.games;
			for (size_t source = 0; source < SOURCES.size(); ++source)
			{
				const std::string media = ArcadeDB::findMedia(games[i], SOURCES[source]);
				CHECK(media == old[i].medias[source], SOURCES[source] + " " + page);
				counts.medias += media.empty() ? 0 : 1;
			}
		}
	}

	void compare(Counts& counts)
	{
		hasErrors = oneIn(2);
		try
		{
			compareGames(counts);
		}
		catch (std::logic_error&)
		{
			++counts.stopped;
		}
	}

	std::string hostileText(size_t most)
	{
		static const unsigned char pool[] = { 0, '\n', '\r', ' ', '\t', '.', '(', ')', '/', '&', '=', '%', '_', '-', 0xC3, 0xA9, 0xFF, 'a', 'Z', '0' };
		std::string out;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			out.push_back(static_cast<char>(generator() % 3 == 0 ? pool[generator() % (sizeof(pool) / sizeof(pool[0]))] : (generator() & 0xFF)));
		return out;
	}

	struct ResultOut
	{
		std::vector<std::pair<int, std::string>> fields;
		std::vector<std::pair<int, std::pair<std::string, std::string>>> medias;
	};

	void addResultField(void* out, uint8_t id, EsText value) noexcept
	{
		static_cast<ResultOut*>(out)->fields.push_back({ id, text(value) });
	}

	void addResultMedia(void* out, uint8_t id, EsText url, EsText format) noexcept
	{
		static_cast<ResultOut*>(out)->medias.push_back({ id, { text(url), text(format) } });
	}

	void readOldDate(void*, EsText value, EsText format, void* out, EsAppend appendOut, bool* isValid)
	{
		const std::pair<std::string, bool> parsed = OldArcadeDBRules::date(text(value), text(format));
		*isValid = parsed.second;
		appendOut(out, reinterpret_cast<const uint8_t*>(parsed.first.data()), parsed.first.size());
	}

	void compareRules(const EsGenres* genres, size_t& results)
	{
		for (int i = 0; i < 4000; ++i)
		{
			const bool hasSystem = oneIn(2);
			const std::string systemName = oneIn(3) ? pick({ "teknoparrot", "TeknoParrot", "arcade", "", "nes" }) : hostileText(15);
			const bool hasArcade = oneIn(2), hasNeogeo = oneIn(2), hasLcd = oneIn(2);
			CHECK(es_arcade_db_supports_platform(hasSystem, view(systemName), hasArcade, hasNeogeo, hasLcd) ==
			        OldArcadeDBRules::supportsPlatform(hasSystem, systemName, hasArcade, hasNeogeo, hasLcd),
			    "supports platform " + systemName);

			const std::string nameOverride = oneIn(3) ? std::string() : hostileText(25);
			const std::string stem = hostileText(30);
			std::string mineUrl;
			es_arcade_db_search_url(view(nameOverride), view(stem), &mineUrl, append);
			CHECK(mineUrl == OldArcadeDBRules::searchUrl(nameOverride, stem), "search url " + nameOverride + "|" + stem);

			const std::string source = pick({ "ss", "mixrbv", "mixrbv1", "mixrbv2", "sstitle", "box-2D", "box-3D", "wheel", "wheel-hd", "marquee", "video", "", "other" });
			CHECK(es_arcade_db_media_index(view(source)) == OldArcadeDBRules::mediaIndex(source), "media index " + source);

			OldArcadeDBRules::Game oldGame;
			const std::string name = hostileText(25);
			const std::string description = hostileText(25);
			const std::string year = oneIn(4) ? std::string() : pick({ "1991", "0", "x", "999999", "-1", "abcd", "2020-01-01", "0000", "9999" });
			const std::string manufacturer = hostileText(15);
			const std::string genre = i % 3 == 0 ? pick({ "Action", "Action, Platform", "Action / Platform", "Platform / Action", "Unknown", "", " " }) : hostileText(15);
			const std::string players = pick({ "", "1", "2", "x", "-1", "999999999999" });
			oldGame.name = name;
			oldGame.description = description;
			oldGame.year = year;
			oldGame.manufacturer = manufacturer;
			oldGame.genre = genre;
			oldGame.players = players;
			for (size_t j = 0; j < 5; ++j)
				oldGame.medias[j] = oneIn(2) ? hostileText(20) : pick({ "https://cdn/a.PNG", "https://cdn/b.jpg?x=1", "https://cdn/c", "" });

			OldArcadeDBRules::MediaSettings settings;
			settings.imageSource = pick({ "ss", "mixrbv", "sstitle", "box-2D", "box-3D", "wheel", "wheel-hd", "marquee", "video", "", "other" });
			settings.thumbSource = oneIn(3) ? settings.imageSource : pick({ "", "ss", "box-2D", "fanart", "other" });
			settings.logoSource = pick({ "", "wheel", "marquee", "wheel-hd", "other" });
			settings.scrapeTitleShot = oneIn(2);
			settings.scrapeVideos = oneIn(2);
			const bool withGenres = i % 2 == 0;

			OldArcadeDBRules::Result oldResult = OldArcadeDBRules::result(oldGame, settings, withGenres);

			EsArcadeDbGame mineGame{};
			mineGame.name = view(oldGame.name);
			mineGame.description = view(oldGame.description);
			mineGame.year = view(oldGame.year);
			mineGame.manufacturer = view(oldGame.manufacturer);
			mineGame.genre = view(oldGame.genre);
			mineGame.players = view(oldGame.players);
			for (size_t j = 0; j < 5; ++j)
				mineGame.medias[j] = view(oldGame.medias[j]);
			const std::string image = settings.imageSource, thumb = settings.thumbSource, logo = settings.logoSource;
			EsArcadeDbMediaSettings mineSettings{ view(image), view(thumb), view(logo), settings.scrapeTitleShot, settings.scrapeVideos };
			const EsScraperDateHost host{ nullptr, readOldDate };
			ResultOut mineOut;
			es_arcade_db_result(&mineGame, &mineSettings, withGenres ? genres : nullptr, &host, &mineOut, addResultField, addResultMedia);
			CHECK(mineOut.fields == oldResult.fields, "result fields " + genre + "|" + year + "|" + std::to_string(withGenres));
			CHECK(mineOut.medias == oldResult.medias, "result medias " + settings.imageSource + "|" + settings.thumbSource + "|" + settings.logoSource);
			results += 1;
		}
	}

}   // namespace

int main()
{
	std::string genrePath = (std::filesystem::temp_directory_path() / "es-arcadedb-genres-XXXXXX").string();
	const int file = mkstemp(genrePath.data());
	if (file < 0)
		return 1;
	close(file);
	std::ofstream(genrePath) << "<genres><genre><id>1</id><nom_en>Action</nom_en></genre><genre><id>10</id><nom_en>Platform</nom_en><parent>1</parent></genre>"
	                            "<genre><id>2</id><nom_en>Shoot</nom_en></genre><genre><id>20</id><nom_en>Sport</nom_en></genre></genres>";
	Reference::Genres::init(genrePath);
	std::string error;
	EsGenres* genres = es_genres_open(view(genrePath), nullptr, [](void*, const EsGenre*) {}, &error, append);
	std::remove(genrePath.c_str());
	CHECK(genres != nullptr, error);

	Counts counts;
	for (int i = 0; i < 10000; ++i)
		compare(counts);
	size_t results = 0;
	compareRules(genres, results);
	es_genres_close(genres);

	std::printf("%zu games and %zu medias compared, %zu results, %zu answers that could stop the program\n", counts.games, counts.medias, results, counts.stopped);
	CHECK(counts.games > 5000 && counts.medias > 20000 && results > 1000, "too few games to compare");

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
