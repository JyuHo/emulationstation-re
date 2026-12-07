// Genres of the gamelist: the XML resource is loaded once and the genres are linked to their parents;
// the name index built from it and the queries over it live in their own files.
#include "Genres.h"
#include "GenresInternal.h"

#include "FileData.h"
#include "Log.h"
#include "SystemConf.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <pugixml/src/pugixml.hpp>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

std::vector<GameGenre*> Genres::mGameGenres;
std::map<int, GameGenre*> Genres::mGenres;
std::map<std::string, int> Genres::mAllGenresNames;

void Genres::init()
{
	std::string xmlpath = ResourceManager::getInstance()->getResourcePath(":/genres.xml");
	if (!Utils::FileSystem::exists(xmlpath))
		return;

	LOG(LogInfo) << "Parsing XML file \"" << xmlpath << "\"...";

	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(WINSTRINGW(xmlpath).c_str());

	if (!result)
	{
		LOG(LogError) << "Error parsing XML file \"" << xmlpath << "\"!\n	" << result.description();
		return;
	}

	pugi::xml_node root = doc.child("genres");
	if (!root)
	{
		LOG(LogError) << "Could not find <genres> node in \"" << xmlpath << "\"!";
		return;
	}

	std::vector<GameGenre*> genres;

	for (pugi::xml_node genre = root.child("genre"); genre; genre = genre.next_sibling("genre"))
	{
		GameGenre* g = new GameGenre();
		
		for (pugi::xml_node node = genre.first_child(); node; node = node.next_sibling())
		{
			std::string name = node.name();
			std::string value = node.text().as_string();

			if (name == "id")
				g->id = Utils::String::toInteger(value);
			else if (name == "parent")
				g->parentId = Utils::String::toInteger(value);
			else if (name == "nom_fr")
				g->nom_fr = value;
			else if (name == "nom_de")
				g->nom_de = value;
			else if (name == "nom_en")
				g->nom_en = value;
			else if (name == "nom_es")
				g->nom_es = value;
			else if (name == "nom_pt")
				g->nom_pt = value;
			else if (name == "nom_ja")
				g->nom_ja = value;
			else if (name == "altname")
				g->altNames.push_back(value);
		}

		if (g->id == 0)
		{
			delete g;
			continue;
		}

		genres.push_back(g);
	}

	for (auto genre : genres)
	{
		if (genre->parentId == 0)
		{
			for (auto child : genres)
				if (child->parentId == genre->id)
					genre->children.push_back(child);
		}
		else
		{
			for (auto parent : genres)
			{
				if (parent->id == genre->parentId)
				{
					genre->parent = parent;
					break;
				}
			}
		}

		mGenres[genre->id] = genre;
		mGameGenres.push_back(genre);
	}
	buildGenreNameIndex(genres, mAllGenresNames);
}
