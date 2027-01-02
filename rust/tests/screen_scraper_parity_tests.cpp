// Compares the games read in the answers of ScreenScraper with the C++ code that was replaced (reference/), on made-up
// answers. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/Genres.h"
#include "reference/OldScreenScraperRules.h"
#include "reference/ScreenScraper.h"
#include "utils/RustTexts.h"
#include "utils/XmlDocument.h"

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <random>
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
		if (!condition && ++failures <= 10)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261224);   // always the same data, so a failure can be reproduced

	std::string pick(std::initializer_list<const char*> list)
	{
		return list.begin()[generator() % list.size()];
	}

	std::string region()
	{
		return pick({ "us", "eu", "jp", "wor", "ss", "fr", "mx", "br", "cus", "de", "" });
	}

	// One time in eight, there is no such attribute
	std::string attribute(const char* name, const std::string& value)
	{
		return generator() % 8 == 0 ? "" : " " + std::string(name) + "=\"" + value + "\"";
	}

	std::string randomText()
	{
		return pick({ "", "Game", "Le jeu", "A &amp;quot;b&amp;quot; &amp;amp;lt; &amp;#39;c", "Sega&amp;nbsp;Europe", "a / b", "<b>x</b>y", "1", " 2 " });
	}

	template <typename Child>
	std::string randomList(const char* name, size_t most, Child child)
	{
		if (generator() % 8 == 0)
			return "";
		std::string xml = "<" + std::string(name) + ">";
		for (size_t count = generator() % (most + 1); count > 0; --count)
			xml += child();
		return xml + "</" + name + ">";
	}

	std::string randomGenre()
	{
		return "<genre" + attribute("id", "1") + attribute("principale", pick({ "0", "1" })) + attribute("langue", pick({ "en", "en", "fr", "es" })) + ">" + pick({ "Action", "Action / Platform", "Platform", "Shoot", "Shoot / Up", "Up", "Adult", "Unknown", "", "Other / x", "Sport", "Race" }) + "</genre>";
	}

	std::string randomMedia()
	{
		const std::string url = pick({ "#screenscraperserveur#medias/a b.png", "https://x/?jeuid=1&amp;systemeid=2&amp;media=ss(us)", "https://x/?jeuid=1&amp;systemeid=2&amp;media=video", "https://x/?media=map(eu)&amp;jeuid=1&amp;systemeid=2", "https://x/?jeuid=&amp;systemeid=2&amp;media=ss", "https://x/?jeuid=3&amp;systemeid=2&amp;media=a(b)(c)a(b)", "https://x/?jeuid=3&amp;systemeid=2&amp;media=wheel(", "https://x/?jeuid=3&amp;systemeid=2&amp;media=wheel()", "" });
		return "<media" + attribute("type", pick({ "ss", "sstitle", "box-2D", "box-3D", "wheel", "wheel-steel", "wheel-hd", "screenmarquee", "video", "video-normalized", "mixrbv1", "mixrbv2", "manuel", "maps", "" })) + attribute("region", region()) + attribute("format", pick({ "png", "jpg", "" })) + ">" + url + "</media>";
	}

	std::string randomGame()
	{
		const auto named = [](const char* name, const char* key)
		{
			return [name, key]
			{
				const std::string value = std::string(key) == "langue" ? pick({ "en", "fr", "es", "wor", "pt", "" }) : region();
				return "<" + std::string(name) + attribute(key, value) + ">" + randomText() + "</" + name + ">";
			};
		};
		std::string xml = "<jeu" + attribute("id", pick({ "12", "", "a" })) + ">";
		xml += randomList("noms", 5, named("nom", "region")) + randomList("synopsis", 3, named("synopsis", "langue"));
		xml += randomList("genres", 6, randomGenre);
		xml += randomList("familles", 4, []
		    { return "<famille" + attribute("principale", pick({ "0", "1" })) + attribute("langue", pick({ "en", "fr", "es" })) + ">" + randomText() + "</famille>"; });
		xml += randomList("dates", 3, []
		    { return "<date" + attribute("region", region()) + ">" + pick({ "1990", "1991-02-03", "" }) + "</date>"; });
		for (const char* name : { "developpeur", "editeur", "joueurs", "sp2kcfg" })
			if (generator() % 4 != 0)
				xml += "<" + std::string(name) + ">" + randomText() + "</" + name + ">";
		if (generator() % 4 != 0)
			xml += "<note>" + pick({ "0", "15", "20", "", "x", "-3" }) + "</note>";
		if (generator() % 4 != 0)
			xml += "<systeme" + attribute("id", pick({ "75", "6", "", "x" })) + ">Arcade</systeme>";
		return xml + randomList("medias", 10, randomMedia) + "</jeu>";
	}

	std::string randomAnswer()
	{
		std::string games;
		for (size_t count = generator() % 3; count > 0; --count)
			games += randomGame();
		if (generator() % 2 == 0)
			games = "<jeux>" + games + "</jeux>";
		return "<?xml version=\"1.0\"?>" + pick({ "<Data>", "<Data><ssuser/>", "<Data>" }) + games + "</Data>";
	}

	void addGame(void* out, const EsScreenScraperGame* found) noexcept
	{
		OldGame game;
		game.set(Field::ScraperId, text(found->id));
		game.set(Field::Name, text(found->name));
		game.set(Field::Players, text(found->players));
		const std::pair<Field, EsText> others[] = { { Field::Desc, found->description }, { Field::Genre, found->genre }, { Field::GenreIds, found->genreIds }, { Field::Family, found->family }, { Field::ReleaseDate, found->releaseDate }, { Field::Developer, found->developer }, { Field::Publisher, found->publisher }, { Field::Keys, found->keys } };
		for (const auto& [field, value] : others)
			game.set(field, text(value));
		for (size_t i = 0; i < found->medias.count; ++i)
			game.urls[found->medias.items[i].source] = { text(found->medias.items[i].url), text(found->medias.items[i].extension) };
		game.isForAdults = found->forAdults;
		game.hasNote = found->hasNote;
		game.note = found->note;
		game.system = found->system;
		static_cast<std::vector<OldGame>*>(out)->push_back(std::move(game));
	}

	void compareGame(const OldGame& game, OldGame& old, const std::string& xml)
	{
		for (const auto& [field, value] : game.fields)
			CHECK(value == old.fields[field], std::to_string(static_cast<int>(field)) + " " + value + " | " + old.fields[field] + " | " + xml);
		for (const auto& [source, media] : game.urls)
			CHECK(media == old.urls[source], media.first + media.second + " | " + old.urls[source].first + old.urls[source].second);
		CHECK(game.urls.size() == old.urls.size(), xml);
		CHECK(game.isForAdults == old.isForAdults && game.hasNote == old.hasNote && game.note == old.note && game.system == old.system, xml);
	}

	struct Counts
	{
		size_t games = 0;
		size_t medias = 0;
		size_t genres = 0;
	};

	void compare(const EsGenres* genres, Counts& counts)
	{
		OldSearch search;
		search.fileRegion = generator() % 2 == 0 ? region() : "";
		for (size_t count = generator() % 3; count > 0; --count)
			search.fileLanguages.insert(pick({ "fr", "en", "jp", "es" }));
		search.locale = pick({ "", "en_US", "fr_FR", "es_ES", "es_MX", "pt_BR", "pt_PT", "ja_JP", "JP_jp", "de", "fr" });
		search.region = generator() % 3 == 0 ? region() : "";
		for (size_t count = generator() % 6; count > 0; --count)
			search.sources.push_back(pick({ "ss", "sstitle", "mixrbv", "mixrbv1", "mixrbv2", "box-2D", "box-3D", "wheel", "wheel-hd", "marquee", "video", "manuel", "maps", "fanart", "" }));
		search.fast = generator() % 2 == 0;

		const std::string xml = randomAnswer();
		Utils::Xml::Document document;
		std::string error;
		CHECK(document.parse(xml, error), xml);
		std::vector<OldGame> old = oldScreenScraperGames(document, search);

		std::string languages;
		for (const std::string& language : search.fileLanguages)
			languages += (languages.empty() ? "" : ",") + language;
		const std::vector<EsText> sources = Utils::RustText::views(search.sources);
		const EsScreenScraperSearch data = { view(languages), view(search.fileRegion), view(search.locale), view(search.region), { sources.data(), sources.size() }, genres, search.fast };
		std::vector<OldGame> games;
		CHECK(es_screen_scraper_games(view(xml), &data, &games, addGame, &error, append) == 0 && error.empty(), xml);

		CHECK(games.size() == old.size(), xml);
		for (size_t i = 0; i < games.size() && i < old.size(); ++i)
		{
			compareGame(games[i], old[i], search.locale + " " + search.fileRegion + " " + languages + " " + xml);
			counts.medias += games[i].urls.size();
			counts.genres += games[i].fields[Field::GenreIds].empty() ? 0 : 1;
		}
		counts.games += games.size();
	}

	void testOtherAnswers()
	{
		const EsScreenScraperSearch search{};
		std::vector<OldGame> games;
		std::string error;
		CHECK(es_screen_scraper_games(view("Erreur : Rom non trouv\xC3\xA9" "e"), &search, &games, addGame, &error, append) == 1 && !error.empty(), error);
		CHECK(es_screen_scraper_games(view("The MAXIMUM threads per minute reached"), &search, &games, addGame, &error, append) == 2, "too many requests");
		CHECK(games.empty(), "games in an error");
		CHECK(es_screen_scraper_threads(view("<Data><ssuser><maxthreads>5</maxthreads></ssuser></Data>")) == 5, "threads");
		CHECK(es_screen_scraper_threads(view("<Data><ssuser/></Data>")) == 0, "no threads");
	}

	bool oneIn(size_t count)
	{
		return generator() % count == 0;
	}

	std::string hostileBytes(size_t most)
	{
		static const unsigned char pool[] = { 0, '\n', '\r', ' ', '\t', '_', '-', '.', '(', ')', '/', '&', '=', '%', '<', '>', 0xC3, 0xA9, 0xFF, 0xFE, 'a', 'Z', '0' };
		std::string out;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			out.push_back(static_cast<char>(generator() % 3 == 0 ? pool[generator() % (sizeof(pool) / sizeof(pool[0]))] : (generator() & 0xFF)));
		return out;
	}

	void addStrings(void* out, EsText value) noexcept
	{
		static_cast<std::vector<std::string>*>(out)->push_back(text(value));
	}

	void addIndex(void* out, size_t index) noexcept
	{
		static_cast<std::vector<size_t>*>(out)->push_back(index);
	}

	struct ResultOut
	{
		std::vector<std::pair<int, std::string>> fields;
		std::vector<std::pair<int, std::pair<std::string, std::string>>> medias;
		std::string p2k;
		int p2kCalls = 0;
	};

	void addScreenField(void* out, uint8_t id, EsText value) noexcept
	{
		static_cast<ResultOut*>(out)->fields.push_back({ id, text(value) });
	}

	void addScreenMedia(void* out, uint8_t id, EsText url, EsText format) noexcept
	{
		static_cast<ResultOut*>(out)->medias.push_back({ id, { text(url), text(format) } });
	}

	void setScreenP2k(void* out, EsText value) noexcept
	{
		ResultOut& result = *static_cast<ResultOut*>(out);
		result.p2k = text(value);
		++result.p2kCalls;
	}

	void readScreenDate(void*, EsText value, EsText format, void* out, EsAppend appendOut, bool* isValid)
	{
		const std::pair<std::string, bool> parsed = OldScreenScraperRules::date(text(value), text(format));
		*isValid = parsed.second;
		appendOut(out, reinterpret_cast<const uint8_t*>(parsed.first.data()), parsed.first.size());
	}

	struct HostState
	{
		std::vector<std::pair<std::string, uint64_t>> sizes;
		bool hasContent = false;
		bool hasFirstContent = false;
		std::string firstContent;
		bool extract = false;
		std::string hash;
		std::vector<std::string> calls;

		uint64_t fileSize(const std::string& path)
		{
			calls.push_back("size(" + path + ")");
			for (const auto& [other, size] : sizes)
				if (other == path)
					return size;
			return 0;
		}

		bool hasContentFiles()
		{
			calls.push_back("hasContentFiles()");
			return hasContent;
		}

		bool firstContentFile(std::string& out)
		{
			calls.push_back("firstContentFile()");
			if (!hasFirstContent)
				return false;
			out = firstContent;
			return true;
		}

		bool extractArchives()
		{
			calls.push_back("extractArchives()");
			return extract;
		}

		std::string hashFile(const std::string& path, bool extractArchives)
		{
			calls.push_back("hashFile(" + path + "," + std::to_string(extractArchives) + ")");
			return hash;
		}
	};

	struct OldHost : OldScreenScraperRules::FileHost
	{
		HostState& state;
		explicit OldHost(HostState& target)
		    : state(target) {}
		uint64_t fileSize(const std::string& path) override
		{
			return state.fileSize(path);
		}
		bool hasContentFiles() override
		{
			return state.hasContentFiles();
		}
		bool firstContentFile(std::string& out) override
		{
			return state.firstContentFile(out);
		}
		bool extractArchives() override
		{
			return state.extractArchives();
		}
		std::string hashFile(const std::string& path, bool extractArchives) override
		{
			return state.hashFile(path, extractArchives);
		}
	};

	uint64_t rustFileSize(void* host, EsText path)
	{
		return static_cast<HostState*>(host)->fileSize(text(path));
	}

	bool rustHasContentFiles(void* host)
	{
		return static_cast<HostState*>(host)->hasContentFiles();
	}

	bool rustFirstContentFile(void* host, void* out, EsAppend appendOut)
	{
		std::string content;
		if (!static_cast<HostState*>(host)->firstContentFile(content))
			return false;
		appendOut(out, reinterpret_cast<const uint8_t*>(content.data()), content.size());
		return true;
	}

	bool rustExtractArchives(void* host)
	{
		return static_cast<HostState*>(host)->extractArchives();
	}

	void rustHashFile(void* host, EsText path, bool extractArchives, void* out, EsAppend appendOut)
	{
		const std::string hash = static_cast<HostState*>(host)->hashFile(text(path), extractArchives);
		appendOut(out, reinterpret_cast<const uint8_t*>(hash.data()), hash.size());
	}

	std::string describeStrings(const std::vector<std::string>& list)
	{
		std::string out;
		for (const std::string& value : list)
			out += "[" + value + "]";
		return out;
	}

	std::string describeIndices(const std::vector<size_t>& list)
	{
		std::string out;
		for (size_t value : list)
			out += std::to_string(value) + ",";
		return out;
	}

	std::string escaped(const std::string& value)
	{
		std::string out;
		static const char* digits = "0123456789ABCDEF";
		for (unsigned char c : value)
		{
			if (c >= 0x20 && c < 0x7F && c != '\\')
				out.push_back(static_cast<char>(c));
			else
			{
				out += "\\x";
				out.push_back(digits[c >> 4]);
				out.push_back(digits[c & 15]);
			}
		}
		return out;
	}

	std::string describeFields(const std::vector<std::pair<int, std::string>>& fields)
	{
		std::string out;
		for (const auto& [id, value] : fields)
			out += std::to_string(id) + "=" + escaped(value) + ";";
		return out;
	}

	std::string describeInputs(const std::vector<std::string>& values)
	{
		std::string out;
		for (const std::string& value : values)
			out += escaped(value) + ",";
		return out;
	}

	void compareScreenRules(const EsGenres* genres)
	{
		for (int i = 0; i < 2500; ++i)
		{
			const std::string devLogin = hostileBytes(30);
			const std::string softName = hostileBytes(20);
			const std::string gameName = hostileBytes(40);
			const std::string user = oneIn(4) ? std::string() : hostileBytes(15);
			const std::string password = oneIn(5) ? std::string() : hostileBytes(15);
			const bool isSearch = oneIn(2);

			std::string mine;
			es_screen_scraper_game_search_url(view(devLogin), view(softName), view(gameName), isSearch, view(user), view(password), &mine, append);
			CHECK(mine == OldScreenScraperRules::gameSearchUrl(devLogin, softName, gameName, isSearch, user, password), "game search url " + gameName);

			mine.clear();
			es_screen_scraper_user_info_url(view(devLogin), view(softName), view(user), view(password), &mine, append);
			CHECK(mine == OldScreenScraperRules::userInfoUrl(devLogin, softName, user, password), "user info url");

			mine.clear();
			es_screen_scraper_search_name(view(gameName), &mine, append);
			CHECK(mine == OldScreenScraperRules::searchName(gameName), "search name " + gameName);

			const std::string displayName = hostileBytes(30);
			const std::string fileName = hostileBytes(30);
			const bool isDirectory = oneIn(2);
			mine.clear();
			es_screen_scraper_file_url(view(devLogin), view(softName), view(displayName), view(fileName), isDirectory, view(user), view(password), &mine, append);
			CHECK(mine == OldScreenScraperRules::fileSearchUrl(devLogin, softName, displayName, fileName, isDirectory, user, password), "file url");

			mine.clear();
			es_screen_scraper_override_search_url(view(devLogin), view(softName), view(displayName), view(user), view(password), &mine, append);
			CHECK(mine == OldScreenScraperRules::overrideSearchUrl(devLogin, softName, displayName, user, password), "override url " + displayName);

			static const uint64_t lengths[] = { 0, 1, 1024ULL * 1024ULL - 1, 1024ULL * 1024ULL, 1024ULL * 1024ULL + 1, 131072ULL * 1024ULL, 131072ULL * 1024ULL + 1, UINT64_MAX };
			const uint64_t length = oneIn(3) ? lengths[generator() % 8] : (generator() & 0xFFFFFFFFFFFFULL);
			CHECK(es_screen_scraper_uses_stored_md5(length) == OldScreenScraperRules::usesStoredMd5(length), "stored md5 " + std::to_string(length));
			CHECK(es_screen_scraper_hashes_file(length) == OldScreenScraperRules::hashesFile(length), "hashes file " + std::to_string(length));

			const std::string md5 = oneIn(4) ? std::string() : hostileBytes(20);
			const std::string crc = oneIn(3) ? std::string() : hostileBytes(12);
			mine.clear();
			es_screen_scraper_hash_query(view(md5), view(crc), &mine, append);
			CHECK(mine == OldScreenScraperRules::hashQuery(md5, crc), "hash query " + md5 + "|" + crc);

			mine.clear();
			es_screen_scraper_romtaille_suffix(length, &mine, append);
			CHECK(mine == OldScreenScraperRules::romtailleSuffix(length), "romtaille");
			const uint16_t platform = static_cast<uint16_t>(generator());
			mine.clear();
			es_screen_scraper_platform_suffix(platform, &mine, append);
			CHECK(mine == OldScreenScraperRules::platformSuffix(platform), "platform suffix " + std::to_string(platform));

			// file query and the calls it makes to the host
			HostState rustState, oldState;
			const std::string basePath = hostileBytes(30);
			const std::string fullPath = oneIn(4) ? pick({ "game.m3u", "GAME.M3U", "a.b.m3u", "game.zip", "a.m3u.tmp", "" }) : hostileBytes(25);
			const std::string firstContent = oneIn(4) ? pick({ "disc.cue", "disc.iso", "a.m3u", "" }) : hostileBytes(20);
			const std::string storedMd5 = oneIn(3) ? std::string() : hostileBytes(10);
			const std::string storedCrc = oneIn(3) ? std::string() : hostileBytes(8);
			const std::string computed = oneIn(4) ? std::string() : hostileBytes(10);
			for (HostState* state : { &rustState, &oldState })
			{
				state->sizes = { { fullPath, length }, { firstContent, length / 2 + 1 } };
				state->hasContent = oneIn(2);
				state->hasFirstContent = oneIn(2);
				state->firstContent = firstContent;
				state->extract = oneIn(2);
				state->hash = computed;
			}
			// The random booleans above must be identical for both states: copy the old state to rust state
			rustState.hasContent = oldState.hasContent;
			rustState.hasFirstContent = oldState.hasFirstContent;
			rustState.extract = oldState.extract;
			rustState.calls.clear();
			oldState.calls.clear();

			std::string query;
			std::string newMd5;
			const bool mineHasMd5 = es_screen_scraper_file_query(view(basePath), view(fullPath), view(storedMd5), view(storedCrc), &rustState,
			    rustFileSize, rustHasContentFiles, rustFirstContentFile, rustExtractArchives, rustHashFile, &query, append, &newMd5, append);
			OldHost oldHost(oldState);
			const auto oldQuery = OldScreenScraperRules::fileQuery(basePath, fullPath, storedMd5, storedCrc, oldHost);
			CHECK(mineHasMd5 == oldQuery.hasMd5 && query == oldQuery.path && newMd5 == oldQuery.md5, "file query " + fullPath + "|" + basePath);
			CHECK(rustState.calls == oldState.calls, "file query calls " + fullPath);

			// platform requests
			std::vector<std::string> numbers;
			for (size_t count = generator() % 6; count > 0; --count)
				numbers.push_back(oneIn(3) ? pick({ "", "0", "6", "75", "65535", "-1", " 5 ", "abc", "100000" }) : hostileBytes(8));
			const std::vector<EsText> numberViews = Utils::RustText::views(numbers);
			std::vector<std::string> mineUrls;
			std::vector<size_t> mineWarnings;
			es_screen_scraper_platform_requests(view(basePath), { numberViews.data(), numberViews.size() }, &mineUrls, addStrings, &mineWarnings, addIndex);
			const auto oldPlan = OldScreenScraperRules::platformRequests(basePath, numbers);
			CHECK(mineUrls == oldPlan.urls && mineWarnings == oldPlan.warnings, "platform requests " + describeInputs(numbers) + " rustUrls=" + describeStrings(mineUrls) + " oldUrls=" + describeStrings(oldPlan.urls) + " rustWarnings=" + describeIndices(mineWarnings) + " oldWarnings=" + describeIndices(oldPlan.warnings));

			// threads and error message
			std::string xml;
			if (oneIn(2))
				xml = pick({ "", "<Data/>", "<Data><ssuser><maxthreads>0</maxthreads></ssuser></Data>", "<Data><ssuser><maxthreads>5</maxthreads></ssuser></Data>", "<Data><ssuser><maxthreads>-3</maxthreads></ssuser></Data>", "<Data><ssuser><maxthreads>999999999999</maxthreads></ssuser></Data>", "<Data><ssuser><maxthreads>x</maxthreads></ssuser></Data>" });
			else
				xml = hostileBytes(100);
			CHECK(es_screen_scraper_usable_threads(view(xml)) == OldScreenScraperRules::usableThreads(xml), "usable threads " + xml);

			const std::string message = oneIn(3) ? pick({ "", " ", "<br>", "a<br>b<br>", "a<BR>b", "<br/>", " \r\n x <br> y \n" }) : hostileBytes(40);
			mine.clear();
			es_screen_scraper_thread_error(view(message), &mine, append);
			CHECK(mine == OldScreenScraperRules::threadError(message), "thread error " + message);

			const std::string response = oneIn(3) ? pick({ "", "<html", "<html>bad", " <html", "<HTML>", "<Data/>" }) : hostileBytes(40);
			CHECK(static_cast<int>(es_screen_scraper_response_kind(view(response))) == OldScreenScraperRules::responseKind(response), "response kind " + response);

			// result
			OldScreenScraperRules::Game oldGame;
			oldGame.id = hostileBytes(12);
			oldGame.name = hostileBytes(25);
			oldGame.description = hostileBytes(25);
			oldGame.genre = i % 3 == 0 ? pick({ "Action", "Action, Platform", "Action / Platform", "Platform / Action", "Unknown", "", " " }) : hostileBytes(15);
			oldGame.genreIds = pick({ "", "1", "1,10", "3,1,10" }); // Rust itself writes these numbers
			oldGame.family = oneIn(3) ? std::string() : hostileBytes(15);
			oldGame.releaseDate = oneIn(4) ? std::string() : pick({ "1994-03-19", "1994", "2020-02-30", "x", "9999-99-99", "1994-03-19T00:00:00", "", "0000" });
			oldGame.developer = oneIn(3) ? std::string() : hostileBytes(15);
			oldGame.publisher = oneIn(3) ? std::string() : hostileBytes(15);
			oldGame.players = hostileBytes(10);
			oldGame.keys = hostileBytes(20);
			static const int32_t systems[] = { -1, 0, 6, 7, 29794, 82826, INT32_MAX };
			oldGame.system = systems[generator() % 7];
			oldGame.hasNote = oneIn(2);
			oldGame.note = static_cast<int32_t>(generator() % 61) - 20;
			oldGame.forAdults = oneIn(2);

			const size_t mediaIdCount = generator() % 5;
			std::vector<uint8_t> mediaIds;
			static const uint8_t validIds[] = { 0, 2, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 26, 27, 29, 30, 31, 32, 33, 36, 37, 39, 40, 41 };
			for (size_t j = 0; j < mediaIdCount; ++j)
				mediaIds.push_back(validIds[generator() % (sizeof(validIds) / sizeof(validIds[0]))]);
			std::vector<OldScreenScraperRules::Media> oldMedias;
			const size_t mediaCount = mediaIdCount == 0 ? 0 : generator() % 6;
			oldMedias.reserve(mediaCount);
			for (size_t j = 0; j < mediaCount; ++j)
			{
				OldScreenScraperRules::Media media;
				media.source = generator() % mediaIdCount;
				media.url = hostileBytes(25);
				media.extension = oneIn(3) ? std::string() : pick({ ".png", ".JPG", ".mp4", ".", "png" });
				oldMedias.push_back(std::move(media));
			}
			std::vector<EsScreenScraperMedia> mineMedias;
			mineMedias.reserve(oldMedias.size());
			for (const auto& media : oldMedias)
				mineMedias.push_back({ media.source, view(media.url), view(media.extension) });

			EsScreenScraperGame mineGame{};
			mineGame.id = view(oldGame.id);
			mineGame.name = view(oldGame.name);
			mineGame.description = view(oldGame.description);
			mineGame.genre = view(oldGame.genre);
			mineGame.genreIds = view(oldGame.genreIds);
			mineGame.family = view(oldGame.family);
			mineGame.releaseDate = view(oldGame.releaseDate);
			mineGame.developer = view(oldGame.developer);
			mineGame.publisher = view(oldGame.publisher);
			mineGame.players = view(oldGame.players);
			mineGame.keys = view(oldGame.keys);
			mineGame.medias = { mineMedias.data(), mineMedias.size() };
			mineGame.system = oldGame.system;
			mineGame.note = oldGame.note;
			mineGame.hasNote = oldGame.hasNote;
			mineGame.forAdults = oldGame.forAdults;
			const bool scrapeRatings = oneIn(2);
			const bool scrapePad = oneIn(2);
			const std::string arcadeFullName = oneIn(2) ? hostileBytes(20) : pick({ "", "Game (World)", "Other (US, rev 2) (bad)", "(World)" });
			const bool withGenres = oneIn(2);
			EsScreenScraperResultSettings mineSettings{ scrapeRatings, scrapePad };
			const EsScraperDateHost host{ nullptr, readScreenDate };
			ResultOut mineResult;
			es_screen_scraper_result(&mineGame, mediaIds.data(), mediaIds.size(), &mineSettings, view(arcadeFullName), withGenres ? genres : nullptr, &host, &mineResult,
			    addScreenField, addScreenMedia, setScreenP2k);
			const OldScreenScraperRules::Result oldResult = OldScreenScraperRules::result(oldGame, oldMedias, mediaIds, scrapeRatings, scrapePad, arcadeFullName, withGenres);
			CHECK(mineResult.fields == oldResult.fields, "result fields " + oldGame.name + "|" + oldGame.genre + "|" + oldGame.genreIds + "|" + oldGame.releaseDate + " rust=" + describeFields(mineResult.fields) + " old=" + describeFields(oldResult.fields));
			CHECK(mineResult.medias == oldResult.medias, "result medias " + oldGame.name);
			CHECK(mineResult.p2k == oldResult.p2k && mineResult.p2kCalls == 1, "result p2k " + oldGame.keys);
		}
	}

}   // namespace

int main()
{
	struct TempFile
	{
		std::string path;
		~TempFile()
		{
			std::remove(path.c_str());
		}
	};

	std::string path = (std::filesystem::temp_directory_path() / "es-screen-scraper-XXXXXX").string();
	const int file = mkstemp(path.data());
	if (file < 0)
		return 1;
	close(file);
	const TempFile temp{ path };
	std::ofstream(path) << "<genres><genre><id>1</id><nom_en>Action</nom_en></genre><genre><id>10</id><nom_en>Platform</nom_en><parent>1</parent></genre>"
	                       "<genre><id>2</id><nom_en>Shoot</nom_en></genre><genre><id>21</id><nom_en>Up</nom_en><parent>2</parent></genre>"
	                       "<genre><id>413</id><nom_en>Adult</nom_en></genre><genre><id>3</id><nom_en>Sport</nom_en></genre><genre><id>30</id><nom_en>Race</nom_en><parent>3</parent></genre></genres>";
	Reference::Genres::init(path);
	std::string error;
	EsGenres* genres = es_genres_open(view(path), nullptr, [](void*, const EsGenre*) {}, &error, append);
	unlink(path.c_str());
	CHECK(genres != nullptr, error);

	testOtherAnswers();
	compareScreenRules(genres);
	Counts counts;
	for (int i = 0; i < 20000; ++i)
		compare(genres, counts);
	es_genres_close(genres);

	std::printf("%zu games, %zu medias, %zu with known genres\n", counts.games, counts.medias, counts.genres);
	CHECK(counts.games > 10000 && counts.medias > 10000 && counts.genres > 5000, "the made-up data is not varied enough");
	std::printf(failures == 0 ? "all tests passed\n" : "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
