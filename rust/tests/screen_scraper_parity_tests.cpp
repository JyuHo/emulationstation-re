// Compares the games read in the answers of ScreenScraper with the C++ code that was replaced (reference/), on made-up
// answers. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "reference/Genres.h"
#include "reference/ScreenScraper.h"
#include "utils/RustTexts.h"
#include "utils/XmlDocument.h"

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
	Counts counts;
	for (int i = 0; i < 20000; ++i)
		compare(genres, counts);
	es_genres_close(genres);

	std::printf("%zu games, %zu medias, %zu with known genres\n", counts.games, counts.medias, counts.genres);
	CHECK(counts.games > 10000 && counts.medias > 10000 && counts.genres > 5000, "the made-up data is not varied enough");
	std::printf(failures == 0 ? "all tests passed\n" : "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
