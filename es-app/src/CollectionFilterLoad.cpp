// Loading saved filter collections.
//
// The XML format mirrors the filter declaration table: one node per filter
// type, each holding the selected keys. Unknown nodes are ignored so older
// files keep loading after new filters are introduced, and a missing file
// simply reports failure to the caller.
#include "FileFilterIndex.h"
#include "romm/RommCatalog.h"

#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"
#include "views/UIModeController.h"
#include "FileData.h"
#include "Log.h"
#include "Settings.h"
#include "LocaleES.h"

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

	Utils::Xml::Document doc;
	std::string error;
	const bool isRead = doc.read(file, error);
	if (!isRead)
	{
		LOG(LogError) << "Could not parse filter collection !";
		LOG(LogError) << error;
		return false;
	}

	// actually read the file
	Utils::Xml::Node root = doc.root().child("filter");
	if (!root)
	{
		LOG(LogError) << "filter collection is missing the <filter> tag!";
		return false;
	}

	if (root.hasAttribute("name"))
		mName = root.attribute("name");
	else
		mName = Utils::FileSystem::getStem(file);

	for (Utils::Xml::Node node = root.firstChild(); node; node = node.next())
	{
		std::string name = node.name();

		if (name == "system")
			mSystemFilter.insert(node.text());
		else if (name == "text")
			mTextFilter = node.text();
		else if (name == "genre")
		{
			auto genre = Genres::fromGenreName(node.text());
			if (genre != nullptr)
				genreIndexFilteredKeys.insert(std::to_string(genre->id));
		}
		else if (name == "family")
			familyIndexFilteredKeys.insert(node.text());
		else if (name == "ratings")
			ratingsIndexFilteredKeys.insert(node.text());
		else if (name == "year")
			yearIndexFilteredKeys.insert(node.text());
		else if (name == "players")
			playersIndexFilteredKeys.insert(node.text());
		else if (name == "pubDev")
			pubDevIndexFilteredKeys.insert(node.text());
		else if (name == "favorites")
			favoritesIndexFilteredKeys.insert(node.text());
		else if (name == "kidGame")
			kidGameIndexFilteredKeys.insert(node.text());
		else if (name == "played")
			playedIndexFilteredKeys.insert(node.text());
		else if (name == "lang")
			langIndexFilteredKeys.insert(node.text());
		else if (name == "region")
			regionIndexFilteredKeys.insert(node.text());
		else if (name == "cheevos")
			cheevosIndexFilteredKeys.insert(node.text());
		else if (name == "vertical")
			verticalIndexFilteredKeys.insert(node.text());
		else if (name == "lightgun")
			lightGunIndexFilteredKeys.insert(node.text());
		else if (name == "wheel")
			wheelIndexFilteredKeys.insert(node.text());
		else if (name == "trackball")
			trackballIndexFilteredKeys.insert(node.text());
		else if (name == "spinner")
			spinnerIndexFilteredKeys.insert(node.text());
		else if (name == "downloaded")
			downloadedIndexFilteredKeys.insert(node.text());
		else if (name == "hasMedia")
			hasMediaIndexFilteredKeys.insert(node.text());
		else if (name == "missingMedia")
			missingMediaIndexFilteredKeys.insert(node.text());
		else if (name == "tag")
			tagIndexFilteredKeys.insert(node.text());
	}

	for (auto& it : mFilterDecl)
	{
		FilterDataDecl& filterData = it.second;
		*(filterData.filteredByRef) = (filterData.currentFilteredKeys->size() > 0);
	}

	return true;
}
