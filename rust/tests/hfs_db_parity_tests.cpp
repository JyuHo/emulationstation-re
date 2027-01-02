// Compares what the scraper of HfsDB reads in Rust with the C++ code it replaced (reference/), on made-up answers.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/HfsDB.h"
#include "reference/OldHfsDBRules.h"
#include "scrapers/HfsDBData.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <random>
#include <stdexcept>
#include <string>
#include <tuple>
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

	std::string detail(const std::string& name, const std::string& value)
	{
		return object(field("name", quoted(name)) + field("value", quoted(value)));
	}

	std::string randomDetail()
	{
		return detail(pick({ "genre", "players", "editor", "developer", "manufacturer", "system", "other" }),
		    pick({ "Action", "2 joueurs", "1 joueur", "+ de 4 joueurs", "", "\\u00c9diteur" }));
	}

	std::string randomMedia()
	{
		const std::string type = pick({ "screenshot", "screenshot", "cover2d", "cover2d", "cover3d", "artwork", "logo", "wheel", "video", "manual", "wallpaper" });
		const std::string kind = pick({ "in game", "title", "front", "back", "Flyer", "Marquee", "" });
		const auto detailOfMedia = [&type]
		{ return detail(type + pick({ "type", "type", "size" }), pick({ "in game", "title", "front", "back", "Flyer", "Marquee" })); };
		return object(field("type", quoted(type)) + field("file", quoted("https://cdn/" + std::to_string(generator() % 1000) + ".png")) +
		    (oneIn(2) ? field("description", quoted(kind)) : "") + (oneIn(2) ? field("metadata", list(2, detailOfMedia)) : ""));
	}

	std::string randomGame()
	{
		std::string fields = field("system", object(field("id", pick({ "29794", "7", "0", "-3" })))) + field("metadata", list(5, randomDetail)) + field("medias", list(8, randomMedia));
		for (const char* name : { "name_fr", "name_en", "description_fr", "description_en" })
			if (!oneIn(3))
				fields += field(name, quoted(pick({ "Sonic", "\\u00c9t\\u00e9", "", "Text.\\r\\nMore." })));
		for (const char* name : { "released_at_WORLD", "released_at_US", "released_at_PAL", "released_at_JPN" })
			if (oneIn(2))
				fields += field(name, pick({ "null", "\"1994-03-19T00:00:00\"", "\"\"" }));
		return object(fields);
	}

	std::string describe(const HfsDB::Game& game)
	{
		std::string text = std::to_string(game.system);
		for (const std::string& part : { game.name, game.description, game.developer, game.publisher, game.genre, game.players })
			text += "|" + part;
		for (const std::string& date : game.releaseDates)
			text += "|" + date;
		return text;
	}

	const std::vector<std::string> SOURCES = { "ss", "mixrbv", "mixrbv1", "mixrbv2", "sstitle", "box-2D", "box-3D", "wheel", "wheel-hd", "marquee", "video", "manual",
		"fanart", "box-2D-back", "", "other" };

	struct Counts
	{
		size_t games = 0;
		size_t medias = 0;
		size_t stopped = 0;
	};

	void compareGames(Counts& counts)
	{
		const std::string page = damaged(object(field("count", pick({ "3", "3", "3", "0" })) + field("results", list(3, randomGame))));
		const std::string language = pick({ "fr", "en", "de" });
		std::string error;
		const bool isRight = HfsDB::checkGames(page, error) == HfsDB::Answer::Right;
		const auto games = isRight ? HfsDB::parseGames(page, language) : std::vector<HfsDB::Game>();

		const auto old = OldHfsDB::process(page, language, SOURCES);
		CHECK(games.size() == old.size(), page);
		for (size_t i = 0; i < games.size() && i < old.size(); ++i)
		{
			CHECK(describe(games[i]) == describe(old[i].game), page);
			++counts.games;
			for (size_t source = 0; source < SOURCES.size(); ++source)
			{
				const std::string media = HfsDB::findMedia(games[i], SOURCES[source]);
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
			const std::string token = damaged(object(field("token", quoted("0123abcd"))));
			CHECK(HfsDB::parseToken(token) == OldHfsDB::token(token), token);
		}
		catch (std::logic_error&)
		{
			++counts.stopped;
		}
	}

	std::string hostileText(size_t most)
	{
		static const unsigned char pool[] = { 0, '\n', '\r', ' ', '\t', ':', ',', '/', '&', '=', '%', '_', '-', 0xC3, 0xA9, 0xFF, 'a', 'Z', '0' };
		std::string out;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			out.push_back(static_cast<char>(generator() % 3 == 0 ? pool[generator() % (sizeof(pool) / sizeof(pool[0]))] : (generator() & 0xFF)));
		return out;
	}

	void addUrl(void* out, EsText url) noexcept
	{
		static_cast<std::vector<std::string>*>(out)->push_back(text(url));
	}

	struct TokenOut
	{
		std::string url;
		std::string body;
		std::string authorization;
	};

	void giveToken(void* out, EsText url, EsText body, EsText authorization) noexcept
	{
		TokenOut& target = *static_cast<TokenOut*>(out);
		target.url = text(url);
		target.body = text(body);
		target.authorization = text(authorization);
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

	void addDirectGame(void* out, const EsHfsDbGame* game) noexcept
	{
		OldHfsDBRules::Game target;
		target.system = game->system;
		target.name = text(game->name);
		target.description = text(game->description);
		target.developer = text(game->developer);
		target.publisher = text(game->publisher);
		target.genre = text(game->genre);
		target.players = text(game->players);
		for (size_t i = 0; i < 4; ++i)
			target.releaseDates[i] = text(game->releaseDates[i]);
		for (size_t i = 0; i < 10; ++i)
			target.medias[i] = text(game->medias[i]);
		static_cast<std::vector<OldHfsDBRules::Game>*>(out)->push_back(std::move(target));
	}

	void readOldDate(void*, EsText value, EsText format, void* out, EsAppend appendOut, bool* isValid)
	{
		const std::pair<std::string, bool> parsed = OldHfsDBRules::date(text(value), text(format));
		*isValid = parsed.second;
		appendOut(out, reinterpret_cast<const uint8_t*>(parsed.first.data()), parsed.first.size());
	}

	std::string describeGame(const OldHfsDBRules::Game& game)
	{
		std::string out = std::to_string(game.system);
		for (const std::string& part : { game.name, game.description, game.developer, game.publisher, game.genre, game.players })
			out += "|" + part;
		for (const std::string& date : game.releaseDates)
			out += "|" + date;
		for (const std::string& media : game.medias)
			out += "|" + media;
		return out;
	}

	void compareRules(size_t& stopped, size_t& resultsCount)
	{
		const std::vector<std::string> decimalSources = { "ss", "sstitle", "box-2D", "box-3D", "wheel", "marquee", "video", "manual", "fanart", "box-2D-back" };
		for (int i = 0; i < 4000; ++i)
		{
			const std::string login = oneIn(4) ? pick({ "", "user", "user:pass", ":pass", "user:", "a:b:c", "user:pa ss" }) : hostileText(30);
			TokenOut mineToken;
			const bool mineHas = es_hfs_db_token_request(view(login), &mineToken, giveToken);
			OldHfsDBRules::TokenRequest oldToken;
			const bool oldHas = OldHfsDBRules::tokenRequest(login, oldToken);
			CHECK(mineHas == oldHas && mineToken.url == oldToken.url && mineToken.body == oldToken.body && mineToken.authorization == oldToken.authorization,
			    "token request " + login + " mine=" + mineToken.url + "|" + mineToken.body + "|" + mineToken.authorization + " old=" + oldToken.url + "|" + oldToken.body + "|" + oldToken.authorization);

			const std::string token = hostileText(30);
			std::string mineAuth;
			es_hfs_db_authorization(view(token), &mineAuth, append);
			CHECK(mineAuth == OldHfsDBRules::authorization(token), "authorization " + token);

			const std::string nameOverride = oneIn(3) ? std::string() : hostileText(25);
			const std::string stem = hostileText(30);
			const bool isArcade = oneIn(2);
			std::vector<std::string> platforms;
			for (size_t count = generator() % 4; count > 0; --count)
				platforms.push_back(hostileText(14));
			const std::vector<EsText> platformViews = Utils::RustText::views(platforms);
			std::vector<std::string> mineUrls;
			es_hfs_db_search_urls(view(nameOverride), view(stem), { platformViews.data(), platformViews.size() }, isArcade, &mineUrls, addUrl);
			const auto oldUrls = OldHfsDBRules::searchUrls(nameOverride, stem, platforms, isArcade);
			CHECK(mineUrls == oldUrls, "search urls " + nameOverride + "|" + stem + "|" + std::to_string(isArcade));

			const std::string locale = oneIn(3) ? pick({ "", "fr", "fr_FR", "EN_us", "_", "a_b_c", "PT_br" }) : hostileText(15);
			std::string mineLanguage;
			es_hfs_db_language(view(locale), &mineLanguage, append);
			CHECK(mineLanguage == OldHfsDBRules::language(locale), "language " + locale);

			const std::string url = oneIn(3) ? pick({ "", "https://x/games?medias__description=a", "medias__description=", "MEDIAS__DESCRIPTION=", "games?search=a" }) : hostileText(40);
			CHECK(es_hfs_db_stops_after_first(view(url)) == OldHfsDBRules::stopsAfterFirst(url), "stops after first " + url);

			const std::string source = pick({ "ss", "mixrbv", "mixrbv1", "mixrbv2", "sstitle", "box-2D", "box-3D", "wheel", "wheel-hd", "marquee", "video", "manual", "fanart", "box-2D-back", "", "other" });
			CHECK(es_hfs_db_media_index(view(source)) == OldHfsDBRules::mediaIndex(source), "media index " + source);

			if (i % 5 == 0)
			{
				hasErrors = oneIn(2);
				const std::string page = damaged(object(field("count", pick({ "3", "3", "3", "1" })) + field("results", list(3, randomGame))));
				std::string checkError;
				if (es_hfs_db_check(view(page), &checkError, append) == 0)
				{
					const std::string lang = pick({ "fr", "en", "de", "" });
					const bool stops = oneIn(2);
					std::vector<OldHfsDBRules::Game> mineGames;
					es_hfs_db_games(view(page), view(lang), stops, &mineGames, addDirectGame);
					try
					{
						auto oldGames = OldHfsDB::process(page, lang, decimalSources);
						if (stops && oldGames.size() > 1)
							oldGames.resize(1);
						CHECK(mineGames.size() == oldGames.size(), "stopped games count " + page);
						for (size_t index = 0; index < mineGames.size() && index < oldGames.size(); ++index)
						{
							OldHfsDBRules::Game old;
							old.system = oldGames[index].game.system;
							old.name = oldGames[index].game.name;
							old.description = oldGames[index].game.description;
							old.developer = oldGames[index].game.developer;
							old.publisher = oldGames[index].game.publisher;
							old.genre = oldGames[index].game.genre;
							old.players = oldGames[index].game.players;
							for (size_t j = 0; j < 4; ++j)
								old.releaseDates[j] = oldGames[index].game.releaseDates[j];
							for (size_t j = 0; j < 10; ++j)
								old.medias[j] = oldGames[index].medias[j];
							CHECK(describeGame(mineGames[index]) == describeGame(old), "stopped game " + std::to_string(index) + " " + page);
							stopped += stops ? 1 : 0;
						}
					}
					catch (const std::logic_error&)
					{
					}
				}
			}

			// result
			OldHfsDBRules::Game oldGame;
			static const int systems[] = { -1, 0, 7, 29794, 82826, 123456789 };
			oldGame.system = systems[generator() % 6];
			oldGame.name = hostileText(25);
			oldGame.description = i % 13 == 0 ? pick({ "", " ", "  \t", "\r\n" }) : hostileText(25);
			oldGame.developer = hostileText(15);
			oldGame.publisher = hostileText(15);
			oldGame.genre = hostileText(15);
			oldGame.players = pick({ "", "1", "2", "x", "999999999999" });
			const std::string dates[] = { "1994-03-19T00:00:00", "", "2020-02-30T00:00:00", "x", "0000-00-00T00:00:00" };
			for (size_t j = 0; j < 4; ++j)
				oldGame.releaseDates[j] = oneIn(2) ? std::string() : dates[generator() % 5];
			for (size_t j = 0; j < 10; ++j)
				oldGame.medias[j] = oneIn(2) ? hostileText(20) : pick({ "https://cdn/a.PNG", "https://cdn/b.jpg?x=1", "https://cdn/c", "" });
			OldHfsDBRules::MediaSettings settings;
			settings.imageSource = pick({ "ss", "sstitle", "box-2D", "box-3D", "wheel", "marquee", "video", "manual", "fanart", "box-2D-back", "", "other" });
			settings.thumbSource = oneIn(3) ? settings.imageSource : pick({ "", "ss", "box-2D", "fanart", "other" });
			settings.logoSource = pick({ "", "wheel", "marquee", "wheel-hd", "other" });
			settings.scrapeTitleShot = oneIn(2);
			settings.scrapeVideos = oneIn(2);
			settings.scrapeManual = oneIn(2);
			settings.scrapeFanart = oneIn(2);
			settings.scrapeBoxBack = oneIn(2);
			const bool arcadeGame = oneIn(2);

			OldHfsDBRules::Result oldResult;
			const bool oldKept = OldHfsDBRules::result(oldGame, arcadeGame, settings, oldResult);

			EsHfsDbGame mineGame{};
			mineGame.system = oldGame.system;
			mineGame.name = view(oldGame.name);
			mineGame.description = view(oldGame.description);
			mineGame.developer = view(oldGame.developer);
			mineGame.publisher = view(oldGame.publisher);
			mineGame.genre = view(oldGame.genre);
			mineGame.players = view(oldGame.players);
			for (size_t j = 0; j < 4; ++j)
				mineGame.releaseDates[j] = view(oldGame.releaseDates[j]);
			for (size_t j = 0; j < 10; ++j)
				mineGame.medias[j] = view(oldGame.medias[j]);
			const std::string image = settings.imageSource, thumb = settings.thumbSource, logo = settings.logoSource;
			EsHfsDbMediaSettings mineSettings{ view(image), view(thumb), view(logo), settings.scrapeTitleShot, settings.scrapeVideos, settings.scrapeManual,
				settings.scrapeFanart, settings.scrapeBoxBack };
			const EsScraperDateHost host{ nullptr, readOldDate };
			ResultOut mineOut;
			const bool mineKept = es_hfs_db_result(&mineGame, arcadeGame, &mineSettings, &host, &mineOut, addResultField, addResultMedia);
			CHECK(mineKept == oldKept, "result kept " + oldGame.description + "|" + std::to_string(arcadeGame) + "|" + std::to_string(oldGame.system));
			if (mineKept && oldKept)
			{
				CHECK(mineOut.fields == oldResult.fields, "result fields " + oldGame.genre + "|" + oldGame.name);
				CHECK(mineOut.medias == oldResult.medias, "result medias " + settings.imageSource + "|" + settings.thumbSource + "|" + settings.logoSource);
				resultsCount += 1;
			}
		}
	}

}   // namespace

int main()
{
	Counts counts;
	for (int i = 0; i < 10000; ++i)
		compare(counts);
	size_t stopped = 0;
	size_t results = 0;
	compareRules(stopped, results);
	CHECK(results > 100, "too few results");

	std::printf("%zu games and %zu medias compared, %zu stopped, %zu results, %zu answers that could stop the program\n", counts.games, counts.medias, stopped, results, counts.stopped);
	CHECK(counts.games > 5000 && counts.medias > 20000, "too few games to compare");

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
