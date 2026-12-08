// Loading saved filter collections.
//
// The XML format mirrors the filter declaration table: one node per filter
// type, each holding the selected keys. Unknown nodes are ignored so older
// files keep loading after new filters are introduced, and a missing file
// simply reports failure to the caller.
#include "FileFilterIndex.h"
#include "romm/RommCatalog.h"

#include "utils/StringUtil.h"
#include "views/UIModeController.h"
#include "FileData.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

#include <pugixml/src/pugixml.hpp>

#include "SystemData.h"
#include "FileData.h"
#include "CollectionSystemManager.h"
#include "Genres.h"
#include "SystemConf.h"
#include "FileTag.h"

#define UNKNOWN_LABEL "UNKNOWN"
#define INCLUDE_UNKNOWN false;

bool CollectionFilter::load(const std::string& file)
{
	if (!Utils::FileSystem::exists(file))
		return false;

	clearAllFilters();

	mPath = file;

	pugi::xml_document doc;
	pugi::xml_parse_result res = doc.load_file(WINSTRINGW(file).c_str());

	if (!res)
	{
		LOG(LogError) << "Could not parse filter collection !";
		LOG(LogError) << res.description();
		return false;
	}

	// actually read the file
	pugi::xml_node root = doc.child("filter");
	if (!root)
	{
		LOG(LogError) << "filter collection is missing the <filter> tag!";
		return false;
	}

	if (root.attribute("name"))
		mName = root.attribute("name").value();
	else
		mName = Utils::FileSystem::getStem(file);

	for (pugi::xml_node node = root.first_child(); node; node = node.next_sibling())
	{
		std::string name = node.name();

		if (name == "system")
			mSystemFilter.insert(node.text().as_string());
		else if (name == "text")
			mTextFilter = node.text().as_string();
		else if (name == "genre")
		{
			auto genre = Genres::fromGenreName(node.text().as_string());
			if (genre != nullptr)
				genreIndexFilteredKeys.insert(std::to_string(genre->id));
		}
		else if (name == "family")
			familyIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "ratings")
			ratingsIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "year")
			yearIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "players")
			playersIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "pubDev")
			pubDevIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "favorites")
			favoritesIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "kidGame")
			kidGameIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "played")
			playedIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "lang")
			langIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "region")
			regionIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "cheevos")
			cheevosIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "vertical")
			verticalIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "lightgun")
			lightGunIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "wheel")
			wheelIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "trackball")
			trackballIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "spinner")
			spinnerIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "downloaded")
			downloadedIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "hasMedia")
			hasMediaIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "missingMedia")
			missingMediaIndexFilteredKeys.insert(node.text().as_string());
		else if (name == "tag")
			tagIndexFilteredKeys.insert(node.text().as_string());
	}

	for (auto& it : mFilterDecl)
	{
		FilterDataDecl& filterData = it.second;
		*(filterData.filteredByRef) = (filterData.currentFilteredKeys->size() > 0);
	}

	return true;
}
