// Name index of the genres: a genre is found by its localized names and its alternate names, and a
// subgenre also by "parent / child". The first pass writes the full names, the second adds the
// short subgenre names without overwriting an existing entry.
#include "Genres.h"
#include "GenresInternal.h"

#include "utils/StringUtil.h"

#include <string>
#include <vector>

void buildGenreNameIndex(const std::vector<GameGenre*>& genres, std::map<std::string, int>& names)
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
