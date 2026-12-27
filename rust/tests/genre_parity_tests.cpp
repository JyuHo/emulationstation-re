// Compares the genres of games read and found in Rust with the C++ code of Genres they replaced (reference/). Built
// with -DES_TESTS=ON, run with ctest and the path of genres.xml.

#include "es_rust.h"
#include "reference/Genres.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	struct Genre
	{
		int id;
		int parentId;
		std::vector<std::string> names;
	};

	void add(void* out, const EsGenre* genre)
	{
		static_cast<std::vector<Genre>*>(out)->push_back({ genre->id, genre->parentId, { text(genre->nameEn), text(genre->nameFr), text(genre->nameDe), text(genre->nameEs), text(genre->namePt), text(genre->nameJa) } });
	}

	void checkName(const EsGenres* genres, const std::string& name)
	{
		const Reference::GameGenre* old = Reference::Genres::fromGenreName(name);
		CHECK(es_genres_find(genres, view(name)) == (old ? old->id : 0), name);

		std::string ids;
		es_genres_find_all(genres, view(name), &ids, Utils::RustText::append);
		CHECK(ids == Reference::Genres::convertGenreToGenreIds(name), name + ": " + ids);
	}

	void testGenres(const std::string& path)
	{
		std::vector<Genre> list;
		std::string error;
		EsGenres* genres = es_genres_open(view(path), &list, add, &error, Utils::RustText::append);
		CHECK(genres != nullptr && error.empty(), error);
		Reference::Genres::init(path);

		const auto& old = Reference::Genres::mGameGenres;
		CHECK(!old.empty() && list.size() == old.size(), path);
		std::vector<std::string> names = { "unknown", "RPG", "" };
		for (size_t i = 0; i < list.size() && i < old.size(); ++i)
		{
			const std::vector<std::string> oldNames = { old[i]->nom_en, old[i]->nom_fr, old[i]->nom_de, old[i]->nom_es, old[i]->nom_pt, old[i]->nom_ja };
			CHECK(list[i].id == old[i]->id && list[i].parentId == old[i]->parentId && list[i].names == oldNames, old[i]->nom_en);
			names.insert(names.end(), oldNames.begin(), oldNames.end());
			names.insert(names.end(), old[i]->altNames.begin(), old[i]->altNames.end());
		}
		for (const auto& [name, id] : Reference::Genres::mAllGenresNames)
			names.push_back(name);

		for (const std::string& name : names)
		{
			checkName(genres, name);
			checkName(genres, Utils::String::toLower(name));
		}
		for (int i = 0; i < 50000; ++i)
		{
			std::string list = names[generator() % names.size()];
			for (size_t count = 1 + generator() % 3; count > 0; --count)
				list += std::vector<std::string>{ ",", ", ", "/", " / ", " ", "//" }[generator() % 6] + names[generator() % names.size()];
			// the old code did not find a whole name with spaces around it
			checkName(genres, Utils::String::trim(list));
		}
		es_genres_close(genres);

		CHECK(es_genres_open(view(path + ".none"), &list, add, &error, Utils::RustText::append) == nullptr && !error.empty(), path);
		CHECK(es_genres_find(nullptr, view(path)) == 0, path);
	}
}

int main(int argc, char** argv)
{
	testGenres(argc > 1 ? argv[1] : "resources/genres.xml");

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
