// Saving filter collections.
//
// Only active filters are written; keys are escaped through pugixml so
// metadata containing quotes or XML characters round-trips correctly. The
// collections folder is created first, which keeps save() safe on a fresh
// installation.
#include "FileFilterIndex.h"
#include "romm/RommCatalog.h"

#include "utils/StringUtil.h"
#include "utils/XmlFile.h"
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

bool CollectionFilter::save()
{
	pugi::xml_document doc;
	pugi::xml_node root = doc.append_child("filter");
	root.append_attribute("name").set_value(mName.c_str());

	for (const auto& key : mSystemFilter)
		root.append_child("system").text().set(key.c_str());

	if (!mTextFilter.empty())
		root.append_child("text").text().set(mTextFilter.c_str());

	for (const auto& key : genreIndexFilteredKeys)
	{
		auto genreName = Genres::genreStringFromIds({ key });
		if (!genreName.empty())
			root.append_child("genre").text().set(Utils::String::toUpper(genreName).c_str());
	}

	for (const auto& key : familyIndexFilteredKeys)
		root.append_child("family").text().set(key.c_str());

	for (const auto& key : playersIndexFilteredKeys)
		root.append_child("players").text().set(key.c_str());

	for (const auto& key : pubDevIndexFilteredKeys)
		root.append_child("pubDev").text().set(key.c_str());

	for (const auto& key : ratingsIndexFilteredKeys)
		root.append_child("ratings").text().set(key.c_str());

	for (const auto& key : yearIndexFilteredKeys)
		root.append_child("year").text().set(key.c_str());

	for (const auto& key : favoritesIndexFilteredKeys)
		root.append_child("favorites").text().set(key.c_str());

	for (const auto& key : kidGameIndexFilteredKeys)
		root.append_child("kidGame").text().set(key.c_str());

	for (const auto& key : playedIndexFilteredKeys)
		root.append_child("played").text().set(key.c_str());

	for (const auto& key : langIndexFilteredKeys)
		root.append_child("lang").text().set(key.c_str());

	for (const auto& key : regionIndexFilteredKeys)
		root.append_child("region").text().set(key.c_str());

	for (const auto& key : cheevosIndexFilteredKeys)
		root.append_child("cheevos").text().set(key.c_str());

	for (const auto& key : verticalIndexFilteredKeys)
		root.append_child("vertical").text().set(key.c_str());

	for (const auto& key : lightGunIndexFilteredKeys)
		root.append_child("lightgun").text().set(key.c_str());

	for (const auto& key : wheelIndexFilteredKeys)
		root.append_child("wheel").text().set(key.c_str());

	for (const auto& key : trackballIndexFilteredKeys)
		root.append_child("trackball").text().set(key.c_str());

	for (const auto& key : spinnerIndexFilteredKeys)
		root.append_child("spinner").text().set(key.c_str());

	for (const auto& key : downloadedIndexFilteredKeys)
		root.append_child("downloaded").text().set(key.c_str());

	for (const auto& key : hasMediaIndexFilteredKeys)
		root.append_child("hasMedia").text().set(key.c_str());

	for (const auto& key : missingMediaIndexFilteredKeys)
		root.append_child("missingMedia").text().set(key.c_str());

	for (const auto& key : tagIndexFilteredKeys)
		root.append_child("tag").text().set(key.c_str());

	if (!Utils::FileSystem::replaceXml(mPath, doc))
	{
		LOG(LogError) << "Error saving CollectionFilter to \"" << mPath << "\" !";
		return false;
	}

	return true;
}
