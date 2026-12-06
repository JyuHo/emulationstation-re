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

bool CollectionFilter::create(const std::string name)
{
	mName = name;
	mPath = getCollectionsFolder() + "/" + mName + ".xcc";
	return save();
}

bool CollectionFilter::createFromSystem(const std::string name, SystemData* system)
{
	FileFilterIndex* filter = system->getFilterIndex();
	if (filter == nullptr)
		return false;

	mSystemFilter.clear();

	if (system != nullptr && !system->isCollection() && system->isGameSystem() && system->getName() != "all")
		mSystemFilter.insert(system->getName());

	resetIndex();

	mTextFilter = filter->mTextFilter;
	importIndex(filter);

	for (auto& it : mFilterDecl)
	{
		FilterDataDecl& filterData = it.second;
		*(filterData.filteredByRef) = (filterData.currentFilteredKeys->size() > 0);
	}

	mName = name;
	mPath = getCollectionsFolder() + "/" + mName + ".xcc";

	return save();
}

bool CollectionFilter::load(const std::string file)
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

bool CollectionFilter::save()
{
	pugi::xml_document doc;
	pugi::xml_node root = doc.append_child("filter");
	root.append_attribute("name").set_value(mName.c_str());

	for (auto key : mSystemFilter)
		root.append_child("system").text().set(key.c_str());

	if (!mTextFilter.empty())
		root.append_child("text").text().set(mTextFilter.c_str());

	for (auto key : genreIndexFilteredKeys)
	{
		auto genreName = Genres::genreStringFromIds({ key });
		if (!genreName.empty())
			root.append_child("genre").text().set(Utils::String::toUpper(genreName).c_str());
	}

	for (auto key : familyIndexFilteredKeys)
		root.append_child("family").text().set(key.c_str());

	for (auto key : playersIndexFilteredKeys)
		root.append_child("players").text().set(key.c_str());

	for (auto key : pubDevIndexFilteredKeys)
		root.append_child("pubDev").text().set(key.c_str());

	for (auto key : ratingsIndexFilteredKeys)
		root.append_child("ratings").text().set(key.c_str());

	for (auto key : yearIndexFilteredKeys)
		root.append_child("year").text().set(key.c_str());

	for (auto key : favoritesIndexFilteredKeys)
		root.append_child("favorites").text().set(key.c_str());

	for (auto key : kidGameIndexFilteredKeys)
		root.append_child("kidGame").text().set(key.c_str());

	for (auto key : playedIndexFilteredKeys)
		root.append_child("played").text().set(key.c_str());

	for (auto key : langIndexFilteredKeys)
		root.append_child("lang").text().set(key.c_str());

	for (auto key : regionIndexFilteredKeys)
		root.append_child("region").text().set(key.c_str());

	for (auto key : cheevosIndexFilteredKeys)
		root.append_child("cheevos").text().set(key.c_str());

	for (auto key : verticalIndexFilteredKeys)
		root.append_child("vertical").text().set(key.c_str());

	for (auto key : lightGunIndexFilteredKeys)
		root.append_child("lightgun").text().set(key.c_str());

	for (auto key : wheelIndexFilteredKeys)
		root.append_child("wheel").text().set(key.c_str());

	for (auto key : trackballIndexFilteredKeys)
		root.append_child("trackball").text().set(key.c_str());

	for (auto key : spinnerIndexFilteredKeys)
		root.append_child("spinner").text().set(key.c_str());

	for (auto key : downloadedIndexFilteredKeys)
		root.append_child("downloaded").text().set(key.c_str());

	for (auto key : hasMediaIndexFilteredKeys)
		root.append_child("hasMedia").text().set(key.c_str());

	for (auto key : missingMediaIndexFilteredKeys)
		root.append_child("missingMedia").text().set(key.c_str());

	for (auto key : tagIndexFilteredKeys)
		root.append_child("tag").text().set(key.c_str());

	if (!doc.save_file(WINSTRINGW(mPath).c_str()))
	{
		LOG(LogError) << "Error saving CollectionFilter to \"" << mPath << "\" !";
		return false;
	}

	return true;
}

bool CollectionFilter::isFiltered()
{
	return mSystemFilter.size() > 0 || FileFilterIndex::isFiltered();
}

int CollectionFilter::showFile(FileData* game)
{
	if (game == nullptr)
		return 0;

	if (mSystemFilter.size() > 0 && game->getSourceFileData() != nullptr && game->getSourceFileData()->getSystem() != nullptr)
	{
		std::string system = game->getSourceFileData()->getSystem()->getName();
		if (!isSystemSelected(system))
			return 0;
	}

	return FileFilterIndex::showFile(game);
}

bool CollectionFilter::isSystemSelected(const std::string name)
{
	if (mSystemFilter.size() == 0)
		return true;

	return mSystemFilter.find(name) != mSystemFilter.cend();
}

void CollectionFilter::setSystemSelected(const std::string name, bool value)
{
	auto sys = mSystemFilter.find(name);
	if (sys == mSystemFilter.cend())
	{
		if (value)
			mSystemFilter.insert(name);
	}
	else if (!value)
		mSystemFilter.erase(sys);
}

void CollectionFilter::resetSystemFilter()
{
	mSystemFilter.clear();
}
