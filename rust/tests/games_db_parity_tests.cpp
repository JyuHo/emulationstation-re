// Compares what the scraper of TheGamesDB reads in Rust with the C++ code it replaced (reference/), on made-up answers.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/Genres.h"
#include "reference/GamesDB.h"
#include "reference/OldGamesDBRules.h"
#include "scrapers/GamesDBData.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <random>
#include <stdexcept>
#include <string>
#include <tuple>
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

	std::string id()
	{
		return std::to_string(1 + generator() % 4);
	}

	std::string randomNames(const char* resource)
	{
		std::string entries;
		for (const char* number : { "1", "2", "3" })
			entries += field(number, object(field("id", id()) + field("name", quoted(pick({ "Capcom", "Sega", "", "\\u00c9a" })))));
		return object(field("data", object(field(resource, object(entries)))));
	}

	// The covers always have a side, the other pictures do not
	std::string randomCover()
	{
		return object(field("type", quoted("boxart")) + field("side", quoted(pick({ "front", "back" }))) + field("filename", quoted(pick({ "a.jpg", "b/c.png", "d.jpg" }))));
	}

	std::string randomPicture()
	{
		return object(field("type", quoted(pick({ "boxart", "boxart", "fanart", "clearlogo", "screenshot", "titlescreen" }))) +
		    field("side", pick({ "\"front\"", "\"back\"", "null" })) + field("filename", quoted(pick({ "a.jpg", "b/c.png", "d.jpg" }))));
	}

	std::string randomPictures(std::string (*picture)())
	{
		std::string games;
		for (const char* number : { "1", "2", "3", "4" })
			games += field(number, list(4, picture));
		return object(games);
	}

	std::string randomGame()
	{
		return object(field("id", id()) + field("game_title", quoted(pick({ "Sonic", "\\u00c9t\\u00e9", "" }))) + field("overview", quoted(pick({ "Text.\\r\\nMore.", "" }))) +
		    field("release_date", pick({ "\"1994-03-19\"", "\"\"", "null" })) + field("players", pick({ "1", "2", "null" })) + field("developers", list(3, id)) +
		    field("publishers", list(2, id)) + field("genres", pick({ "null", "[1,2]", "[3]", "[2,2]" })));
	}

	std::string randomPage()
	{
		const std::string boxart = object(field("base_url", object(field("thumb", quoted("https://cdn/thumb/")))) + field("data", randomPictures(randomCover)));
		return object(field("data", object(field("games", list(4, randomGame)))) + field("include", object(field("boxart", boxart))));
	}

	std::string describe(const GamesDB::Game& game, const GamesDB::Medias& medias)
	{
		std::string text = std::to_string(game.id);
		for (const std::string& part : { game.name, game.description, game.releaseDate, game.developer, game.publisher, game.genre, game.players })
			text += "|" + part;
		for (const auto& [type, url] : medias)
			text += "|" + type + "=" + url;
		return text;
	}

	std::string damaged(std::string text)
	{
		if (hasErrors && oneIn(30))
			text.erase(generator() % text.size(), 1);
		return text;
	}

	struct Counts
	{
		size_t games = 0;
		size_t left = 0;
		size_t stopped = 0;
	};

	// A picture without its folder is left out: these answers are compared without their pictures
	bool hasFolders(const std::string& images)
	{
		return images.find(R"("base_url":{"medium":"https://cdn/medium/","large":"https://cdn/large/",)") != std::string::npos;
	}

	bool hasWholePictures(const GamesDB::Medias& medias)
	{
		for (const auto& [type, url] : medias)
			if (url.empty() || url.back() == '/')
				return false;
		return true;
	}

	void readNames(GamesDB::Names& names, OldGamesDB::Names& old, Counts& counts)
	{
		const char* const resources[] = { "developers", "publishers", "genres" };
		std::unordered_map<int, std::string>* const lists[] = { &old.developers, &old.publishers, &old.genres };
		for (int kind = 0; kind < 3; ++kind)
		{
			const std::string json = damaged(randomNames(resources[kind]));
			std::string error;
			const bool isRead = names.read(static_cast<GamesDB::Kind>(kind), json, error);
			try
			{
				CHECK(isRead == (OldGamesDB::loadResource(*lists[kind], resources[kind], json) == 0) && isRead == error.empty(), json);
			}
			catch (std::logic_error&)
			{
				++counts.stopped;
				CHECK(!isRead, json);
			}
		}
	}

	void compare(Counts& counts)
	{
		hasErrors = oneIn(2);
		GamesDB::Names names;
		OldGamesDB::Names oldNames;
		readNames(names, oldNames, counts);

		const std::string page = damaged(randomPage());
		const std::string images = damaged(object(field("data", object(field("base_url", object(field("medium", quoted("https://cdn/medium/")) + field("large", quoted("https://cdn/large/")))) +
		                                                           field("images", randomPictures(randomPicture))))));
		std::string error;
		const bool isRight = GamesDB::checkGames(page, error) == GamesDB::Answer::Right;
		const auto games = isRight ? GamesDB::parseGames(page, names) : std::vector<GamesDB::Game>();
		const auto ids = GamesDB::parseIds(page);

		try
		{
			CHECK(ids == OldGamesDB::ids(page), page);
			bool wrong = false;
			const auto old = OldGamesDB::process(page, images, oldNames, wrong);
			CHECK(wrong ? games.size() >= old.size() : games.size() == old.size(), page);
			if (wrong || games.size() != old.size())
			{
				++counts.left;
				return;
			}

			for (size_t i = 0; i < old.size(); ++i)
			{
				if (!hasFolders(images) || !hasWholePictures(old[i].second))
				{
					CHECK(describe(games[i], {}) == describe(old[i].first, {}), page);
					continue;
				}

				GamesDB::Medias medias;
				if (!games[i].boxart.empty())
					medias["boxart"] = games[i].boxart;
				GamesDB::parseImages(images, games[i].id, medias);
				CHECK(describe(games[i], medias) == describe(old[i].first, old[i].second), page + "\n" + images);
				++counts.games;
			}
		}
		catch (std::logic_error&)
		{
			++counts.stopped;
		}
	}

	void addDependency(void* out, EsText id, EsText url) noexcept
	{
		static_cast<std::vector<std::pair<std::string, std::string>>*>(out)->push_back({ text(id), text(url) });
	}

	struct ResultOut
	{
		std::vector<std::pair<int, std::string>>* fields;
		std::vector<std::pair<int, std::string>>* medias;
	};

	void addGamesDbField(void* out, uint8_t id, EsText value) noexcept
	{
		static_cast<ResultOut*>(out)->fields->push_back({ id, text(value) });
	}

	void addGamesDbMedia(void* out, uint8_t id, EsText url) noexcept
	{
		static_cast<ResultOut*>(out)->medias->push_back({ id, text(url) });
	}

	void readOldDate(void*, EsText value, EsText format, void* out, EsAppend appendOut, bool* isValid)
	{
		const std::pair<std::string, bool> parsed = OldGamesDBRules::date(text(value), text(format));
		*isValid = parsed.second;
		appendOut(out, reinterpret_cast<const uint8_t*>(parsed.first.data()), parsed.first.size());
	}

	std::string rustResourceDir(const std::string& cache)
	{
		std::string out;
		es_games_db_resources_dir(view(cache), &out, append);
		return out;
	}

	std::string rustResourceUrl(const std::string& endpoint, const std::string& key)
	{
		std::string out;
		es_games_db_resource_url(view(endpoint), view(key), &out, append);
		return out;
	}

	std::string rustImagesUrl(const std::string& key, int32_t id)
	{
		std::string out;
		es_games_db_images_url(view(key), id, &out, append);
		return out;
	}

	std::string rustSearchRequest(const std::string& key, const std::string& nameOverride, const std::string& cleanName, const std::vector<std::string>& platforms, bool& isById)
	{
		const std::vector<EsText> views = Utils::RustText::views(platforms);
		std::string out;
		isById = es_games_db_search_request(view(key), view(nameOverride), view(cleanName), { views.data(), views.size() }, &out, append);
		return out;
	}

	std::vector<std::pair<std::string, std::string>> rustDependencies(const std::string& json, const std::string& key)
	{
		std::vector<std::pair<std::string, std::string>> out;
		es_games_db_dependencies(view(json), view(key), &out, addDependency);
		return out;
	}

	std::string hostileText(size_t most)
	{
		static const unsigned char pool[] = { 0, '\n', ' ', '/', '\\', '?', '&', '=', '%', ':', ',', '(', ')', '_', 0xC3, 0xA9, 0xFF, 'a', 'Z', '0' };
		std::string out;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			out.push_back(static_cast<char>(generator() % 3 == 0 ? pool[generator() % (sizeof(pool) / sizeof(pool[0]))] : (generator() & 0xFF)));
		return out;
	}

	std::string describeFields(const std::vector<std::pair<int, std::string>>& fields)
	{
		std::string out;
		for (const auto& [id, value] : fields)
			out += std::to_string(id) + "=" + value + ";";
		return out;
	}

	struct RulesCounts
	{
		size_t kept = 0;
		size_t medias = 0;
		size_t rejected = 0;
	};

	void compareRules(const EsGenres* genres, RulesCounts& counts)
	{
		for (int i = 0; i < 4000; ++i)
		{
			const std::string cache = oneIn(3) ? pick({ "", "/", "/cache", "C:\\cache\\", "//x//y/", "\xFF" }) : hostileText(40);
			CHECK(rustResourceDir(cache) == OldGamesDBRules::resourcesDir(cache), "resources dir " + cache);

			const std::string endpoint = oneIn(2) ? pick({ "/Developers", "/Genres", "", "/a?b", "\\x" }) : hostileText(30);
			const std::string key = hostileText(30);
			CHECK(rustResourceUrl(endpoint, key) == OldGamesDBRules::resourceUrl(endpoint, key), "resource url " + endpoint + "|" + key);

			static const int32_t gameIds[] = { 0, 1, -1, 2147483647, -2147483647, INT32_MIN };
			const int32_t gameId = gameIds[generator() % 6];
			const std::string imagesApiKey = hostileText(20);
			CHECK(rustImagesUrl(imagesApiKey, gameId) == OldGamesDBRules::imagesUrl(imagesApiKey, gameId), "images url " + imagesApiKey + "|" + std::to_string(gameId));

			const std::string nameOverride = oneIn(3) ? std::string() : (oneIn(2) ? "id:" + hostileText(10) : hostileText(20));
			const std::string cleanName = hostileText(20);
			const std::string apiKey = hostileText(15);
			std::vector<std::string> platforms;
			for (size_t count = generator() % 4; count > 0; --count)
				platforms.push_back(hostileText(10));
			bool mineById = false;
			const std::string mineRequest = rustSearchRequest(apiKey, nameOverride, cleanName, platforms, mineById);
			const OldGamesDBRules::SearchRequest oldRequest = OldGamesDBRules::searchRequest(apiKey, nameOverride, cleanName, platforms);
			CHECK(mineById == oldRequest.isById && mineRequest == oldRequest.url, "search request " + nameOverride + "|" + cleanName);

			std::string page;
			if (i % 5 == 0)
				page = pick({ "", "{", "{\"data\":{\"games\":null}}", "{\"data\":{\"games\":[{\"id\":-3},{\"id\":\"x\"},{\"id\":7},{\"id\":7}]}}", "{\"data\":{\"games\":[{}]}}" });
			else
				page = damaged(object(field("data", object(field("games", list(4, []
				                                                              { return object(field("id", pick({ "1", "2", "-5", "2147483647", "0", "\"7\"" }))); }))))));
			const auto mineDeps = rustDependencies(page, apiKey);
			const auto oldDeps = OldGamesDBRules::dependencies(page, apiKey);
			CHECK(mineDeps == oldDeps, "dependencies " + page);

			// resources metadata
			if (i == 0)
			{
				CHECK(es_games_db_resource_wait_iterations() == OldGamesDBRules::resourceWaitIterations(), "resource wait iterations");
				CHECK(es_games_db_resource_poll_ms() == OldGamesDBRules::resourcePollMs(), "resource poll ms");
				const auto oldResources = OldGamesDBRules::resources();
				size_t index = 0;
				for (;; ++index)
				{
					EsGamesDbResource resource{};
					if (!es_games_db_resource(index, &resource))
						break;
					CHECK(index < oldResources.size(), "resource count");
					if (index < oldResources.size())
					{
						CHECK(resource.kind == oldResources[index].first && text(resource.file) == oldResources[index].second.first &&
						        text(resource.endpoint) == oldResources[index].second.second,
						    "resource " + std::to_string(index));
					}
				}
				CHECK(index == oldResources.size(), "resource count end");
			}

			// result and result_fields
			OldGamesDBRules::Game oldGame;
			oldGame.id = static_cast<int32_t>(generator());
			const std::string name = hostileText(25);
			const std::string description = i % 11 == 0 ? pick({ "", " ", "   \t", "\r\n" }) : hostileText(25);
			const std::string release = oneIn(4) ? std::string() : pick({ "1994-03-19", "2020-02-30", "x", "1994-3-1", "0000-00-00", "9999-99-99", "1994-03-19T00:00:00" });
			const std::string developer = hostileText(15);
			const std::string publisher = hostileText(15);
			const std::string genre = i % 3 == 0 ? pick({ "Action", "Action, Platform", "Action / Platform", "Platform / Action", "Unknown", "", " " }) : hostileText(15);
			const std::string players = pick({ "", "1", "2", "-1", "999999999999", "x" });
			const std::string boxart = hostileText(20);
			oldGame.name = name;
			oldGame.description = description;
			oldGame.releaseDate = release;
			oldGame.developer = developer;
			oldGame.publisher = publisher;
			oldGame.genre = genre;
			oldGame.players = players;
			oldGame.boxart = boxart;

			const std::string imageSource = pick({ "ss", "sstitle", "box-2D", "box-3D", "wheel", "marquee", "wheel-hd", "fanart", "box-2D-back", "", "other", "mixrbv2" });
			const std::string thumbSource = oneIn(3) ? imageSource : pick({ "", "ss", "box-2D", "fanart", "other" });
			const std::string logoSource = pick({ "", "wheel", "marquee", "wheel-hd", "other" });
			const bool titleShot = oneIn(2), fanart = oneIn(2), boxBack = oneIn(2);
			OldGamesDBRules::MediaSettings oldSettings{ imageSource, thumbSource, logoSource, titleShot, fanart, boxBack };

			std::vector<std::pair<std::string, std::string>> mediaList;
			for (const char* kind : { "screenshot", "titlescreen", "boxart", "clearlogo", "fanart", "box-2D-back", "other" })
				if (oneIn(2))
					mediaList.push_back({ kind, hostileText(20) });

			EsGamesDbGame mineGame{};
			mineGame.id = oldGame.id;
			mineGame.name = view(name);
			mineGame.description = view(description);
			mineGame.releaseDate = view(release);
			mineGame.developer = view(developer);
			mineGame.publisher = view(publisher);
			mineGame.genre = view(genre);
			mineGame.players = view(players);
			mineGame.boxart = view(boxart);
			std::vector<EsGamesDbMedia> mineMedias;
			mineMedias.reserve(mediaList.size());
			for (const auto& [kind, url] : mediaList)
				mineMedias.push_back({ view(kind), view(url) });
			const std::string imageSourceCopy = imageSource, thumbCopy = thumbSource, logoCopy = logoSource;
			// views into the local copies are the same texts, kept alive until the call
			EsGamesDbMediaSettings mineSettings{ view(imageSourceCopy), view(thumbCopy), view(logoCopy), titleShot, fanart, boxBack };
			const bool withGenres = i % 2 == 0;
			const EsScraperDateHost host{ nullptr, readOldDate };
			std::vector<std::pair<int, std::string>> mineFields;
			std::vector<std::pair<int, std::string>> mineResultMedias;
			ResultOut out{ &mineFields, &mineResultMedias };
			const bool kept = es_games_db_result(&mineGame, mineMedias.data(), mineMedias.size(), &mineSettings, withGenres ? genres : nullptr, &host,
			    &out, addGamesDbField, addGamesDbMedia);
			OldGamesDBRules::Result oldResult;
			const bool oldKept = OldGamesDBRules::result(oldGame, mediaList, oldSettings, withGenres, oldResult);
			CHECK(kept == oldKept, "result kept " + description + "|" + std::to_string(mediaList.size()));
			if (kept && oldKept)
			{
				CHECK(mineFields == oldResult.fields, "result fields " + genre + "|" + release + "|" + std::to_string(withGenres) + " rust=" + describeFields(mineFields) + " old=" + describeFields(oldResult.fields));
				std::vector<std::pair<int, std::string>> oldMedias;
				for (const auto& [id, media] : oldResult.medias)
					oldMedias.push_back({ id, media.first });
				CHECK(mineResultMedias == oldMedias, "result medias " + imageSource + "|" + thumbSource + "|" + logoSource);
				counts.kept += kept ? 1 : 0;
				counts.medias += mineResultMedias.size();
				counts.rejected += kept ? 0 : 1;
			}
		}
	}

}   // namespace

int main()
{
	std::string genrePath = (std::filesystem::temp_directory_path() / "es-gamesdb-genres-XXXXXX").string();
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
	for (int i = 0; i < 20000; ++i)
		compare(counts);
	RulesCounts rules;
	compareRules(genres, rules);
	es_genres_close(genres);

	std::printf("%zu games compared, %zu pages with a game left out, %zu answers that could stop the program\n", counts.games, counts.left, counts.stopped);
	CHECK(counts.games > 8000 && rules.kept > 500 && rules.rejected > 0, "too few games to compare");

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
