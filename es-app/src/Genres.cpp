// Genres of the gamelist: the XML resource is loaded once, in Rust (rust/es-utils/src/genre.rs), and the genres are
// linked to their parents; the queries over them live in their own files.
#include "Genres.h"

#include "Log.h"
#include "es_rust.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <map>
#include <string>
#include <vector>

std::vector<GameGenre*> Genres::mGameGenres;
std::map<int, GameGenre*> Genres::mGenres;
EsGenres* Genres::mNames = nullptr;

const std::vector<GameGenre*>& Genres::getGameGenres()
{
	return mGameGenres;
}

const EsGenres* Genres::names()
{
	return mNames;
}

void Genres::add(const EsGenre& genre)
{
	auto g = new GameGenre();
	g->id = genre.id;
	g->parentId = genre.parentId;
	g->nom_en = Utils::RustText::text(genre.nameEn);
	g->nom_fr = Utils::RustText::text(genre.nameFr);
	g->nom_de = Utils::RustText::text(genre.nameDe);
	g->nom_es = Utils::RustText::text(genre.nameEs);
	g->nom_pt = Utils::RustText::text(genre.namePt);
	g->nom_ja = Utils::RustText::text(genre.nameJa);
	mGameGenres.push_back(g);
	mGenres[g->id] = g;
}

void Genres::init()
{
	std::string xmlpath = ResourceManager::getInstance()->getResourcePath(":/genres.xml");
	if (!Utils::FileSystem::exists(xmlpath))
		return;

	LOG(LogInfo) << "Parsing XML file \"" << xmlpath << "\"...";

	std::string error;
	mNames = es_genres_open(Utils::RustText::view(xmlpath), nullptr, [](void*, const EsGenre* genre)
	    { add(*genre); }, &error, Utils::RustText::append);
	if (mNames == nullptr)
	{
		LOG(LogError) << "Error parsing XML file \"" << xmlpath << "\"!\n	" << error;
		return;
	}

	for (auto genre : mGameGenres)
	{
		auto parent = mGenres.find(genre->parentId);
		if (genre->parentId == 0 || parent == mGenres.cend())
			continue;

		genre->parent = parent->second;
		if (genre->parent->parentId == 0)
			genre->parent->children.push_back(genre);
	}
}
