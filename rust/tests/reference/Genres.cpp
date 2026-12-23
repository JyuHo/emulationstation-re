// The C++ code of Genres that es-utils/src/genre.rs replaced.
#include "Genres.h"

#include "utils/StringUtil.h"

#include <algorithm>
#include <pugixml/src/pugixml.hpp>
#include <set>

namespace Reference
{
static void buildGenreNameIndex(const std::vector<GameGenre*>& genres, std::map<std::string, int>& names)
{
	for (auto genre : genres)
	{
		if (genre->parent != nullptr)
		{
			if (!genre->nom_en.empty())
				names[Utils::String::toUpper(genre->parent->nom_en) + " / " + Utils::String::toUpper(genre->nom_en)] = genre->id;

			if (!genre->nom_fr.empty())
				names[Utils::String::toUpper(genre->parent->nom_fr) + " / " + Utils::String::toUpper(genre->nom_fr)] = genre->id;

			if (!genre->nom_de.empty())
				names[Utils::String::toUpper(genre->parent->nom_de) + " / " + Utils::String::toUpper(genre->nom_de)] = genre->id;

			if (!genre->nom_es.empty())
				names[Utils::String::toUpper(genre->parent->nom_es) + " / " + Utils::String::toUpper(genre->nom_es)] = genre->id;

			if (!genre->nom_pt.empty())
				names[Utils::String::toUpper(genre->parent->nom_pt) + " / " + Utils::String::toUpper(genre->nom_pt)] = genre->id;

			if (!genre->nom_ja.empty())
				names[Utils::String::toUpper(genre->parent->nom_ja) + " / " + Utils::String::toUpper(genre->nom_ja)] = genre->id;

			for (const auto& altName : genre->altNames)
				names[Utils::String::toUpper(altName)] = genre->id;
		}
		else
		{
			if (!genre->nom_fr.empty())
				names[Utils::String::toUpper(genre->nom_fr)] = genre->id;

			if (!genre->nom_de.empty())
				names[Utils::String::toUpper(genre->nom_de)] = genre->id;

			if (!genre->nom_en.empty())
				names[Utils::String::toUpper(genre->nom_en)] = genre->id;

			if (!genre->nom_es.empty())
				names[Utils::String::toUpper(genre->nom_es)] = genre->id;

			if (!genre->nom_pt.empty())
				names[Utils::String::toUpper(genre->nom_pt)] = genre->id;

			if (!genre->nom_ja.empty())
				names[Utils::String::toUpper(genre->nom_ja)] = genre->id;

			for (const auto& altName : genre->altNames)
				names[Utils::String::toUpper(altName)] = genre->id;
		}
	}

	// Pass-2 : add subgenre without parent label, but never overwrite
	for (auto genre : genres)
	{
		if (genre->parent != nullptr)
		{
			if (!genre->nom_fr.empty() && names.find(Utils::String::toUpper(genre->nom_fr)) == names.cend())
				names[Utils::String::toUpper(genre->nom_fr)] = genre->id;

			if (!genre->nom_de.empty() && names.find(Utils::String::toUpper(genre->nom_de)) == names.cend())
				names[Utils::String::toUpper(genre->nom_de)] = genre->id;

			if (!genre->nom_en.empty() && names.find(Utils::String::toUpper(genre->nom_en)) == names.cend())
				names[Utils::String::toUpper(genre->nom_en)] = genre->id;

			if (!genre->nom_es.empty() && names.find(Utils::String::toUpper(genre->nom_es)) == names.cend())
				names[Utils::String::toUpper(genre->nom_es)] = genre->id;

			if (!genre->nom_pt.empty() && names.find(Utils::String::toUpper(genre->nom_pt)) == names.cend())
				names[Utils::String::toUpper(genre->nom_pt)] = genre->id;

			if (!genre->nom_ja.empty() && names.find(Utils::String::toUpper(genre->nom_ja)) == names.cend())
				names[Utils::String::toUpper(genre->nom_ja)] = genre->id;
		}
	}
}

std::vector<GameGenre*> Genres::mGameGenres;
std::map<int, GameGenre*> Genres::mGenres;
std::map<std::string, int> Genres::mAllGenresNames;

void Genres::init(const std::string& xmlpath)
{
	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_file(xmlpath.c_str());

	if (!result)
	{
		return;
	}

	pugi::xml_node root = doc.child("genres");
	if (!root)
	{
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

std::string Genres::convertGenreToGenreIds(const std::string& text)
{
	auto genre = Utils::String::toUpper(text);
	if (genre.empty())
		return "";

	std::set<int> ids;

	auto g = mAllGenresNames.find(genre);
	if (g != mAllGenresNames.cend())
		ids.insert(g->second);
	else if (std::any_of(genre.cbegin(), genre.cend(), [](const char c)
	             { return c == ',' || c == '/'; }))
	{
		for (const auto& subgenre : Utils::String::splitAny(genre, ",", true))
		{
			auto sg = mAllGenresNames.find(Utils::String::trim(subgenre));
			if (sg != mAllGenresNames.cend())
				ids.insert(sg->second);
			else if (subgenre.find('/') != std::string::npos)
			{
				std::vector<std::string> subItems = Utils::String::splitAny(subgenre, "/", true);
				std::reverse(subItems.begin(), subItems.end());

				for (const auto& subitem : subItems)
				{
					auto sg = mAllGenresNames.find(Utils::String::trim(subitem));
					if (sg != mAllGenresNames.cend())
					{
						ids.insert(sg->second);
						break;
					}
				}
			}
		}
	}

	if (ids.size() > 0)
	{
		std::vector<std::string> list;
		list.reserve(ids.size());
		for (auto id : ids)
			list.push_back(std::to_string(id));

		return Utils::String::join(list, ",");
	}
	return "";
}

GameGenre* Genres::fromGenreName(const std::string& name)
{
	auto g = mAllGenresNames.find(Utils::String::toUpper(name));
	if (g != mAllGenresNames.cend())
		return mGenres[g->second];

	if (name.find('/') != std::string::npos)
	{
		for (const auto& subgenre : Utils::String::splitAny(Utils::String::toUpper(name), "/", true))
		{
			auto sg = mAllGenresNames.find(Utils::String::trim(subgenre));
			if (sg != mAllGenresNames.cend())
				return mGenres[sg->second];
		}
	}

	return nullptr;
}
}   // namespace Reference
