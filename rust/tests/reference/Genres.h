#pragma once
#ifndef ES_REFERENCE_GENRES_H
#define ES_REFERENCE_GENRES_H

#include <map>
#include <string>
#include <vector>

namespace Reference
{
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
	std::vector<std::string> altNames;

	GameGenre* parent;
	std::vector<GameGenre*> children;
};

class Genres
{
public:
	static void init(const std::string& xmlpath);
	static std::string convertGenreToGenreIds(const std::string& text);
	static GameGenre* fromGenreName(const std::string& name);

	static std::vector<GameGenre*> mGameGenres;
	static std::map<int, GameGenre*> mGenres;
	static std::map<std::string, int> mAllGenresNames;
};
}   // namespace Reference

#endif   // ES_REFERENCE_GENRES_H
