#pragma once

#ifndef ES_CORE_GENRES_H
#define ES_CORE_GENRES_H

#include <string>
#include <vector>
#include <map>

#define GENRE_LIGHTGUN 32
#define GENRE_WHEEL 33
#define GENRE_TRACKBALL 34
#define GENRE_SPINNER 35
#define GENRE_ADULT 413

class MetaDataList;
struct EsGenre;
struct EsGenres;
struct EsGenresHost;
struct GenresRustHost;

// A genre of genres.xml, with its names in the languages of the file
struct GameGenre
{
	GameGenre()
	{
		id = 0;
		parentId = 0;
		parent = nullptr;
	}

	int id;
	int parentId;

	std::string nom_en;
	std::string nom_fr;
	std::string nom_de;
	std::string nom_es;
	std::string nom_pt;
	std::string nom_ja;

	std::string& getLocalizedName();

	GameGenre* parent;
	std::vector<GameGenre*> children;
};

// The genres that games can have. They are read once, at the start, and never removed
class Genres
{
	friend struct GenresRustHost;

  public:
	static void init();
	static void convertGenreToGenreIds(MetaDataList* metaData);

	static bool genreExists(int id);
	static bool genreExists(MetaDataList* file, int id);

	static const std::vector<GameGenre*>& getGameGenres();

	// By one of its names, in any language, or by a part of "genre / part". Null if it is unknown
	static GameGenre* fromGenreName(const std::string& name);

	static GameGenre* getGameGenre(const std::string& id);

	// For the functions of es_rust.h. Null if the file could not be read
	static const EsGenres* names();

	static std::string genreStringFromIds(const std::vector<std::string>& ids, bool localized = true);

	static std::vector<std::string> getGenreFiltersNames(MetaDataList* game);

  private:
	static void add(const EsGenre& genre);

	static std::vector<GameGenre*> mGameGenres;
	static std::map<int, GameGenre*> mGenres;
	static EsGenres* mNames;   // finds a genre by its names
};

#endif   // ES_CORE_GENRES_H
