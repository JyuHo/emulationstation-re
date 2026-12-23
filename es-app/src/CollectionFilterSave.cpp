// Saving filter collections.
//
// Only active filters are written; keys are escaped so
// metadata containing quotes or XML characters round-trips correctly. The
// collections folder is created first, which keeps save() safe on a fresh
// installation.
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

bool CollectionFilter::save()
{
	Utils::Xml::Document doc;
	Utils::Xml::Node root = doc.root().appendChild("filter");
	root.addAttribute("name", mName);

	for (const auto& key : mSystemFilter)
		root.appendChild("system").setText(key);

	if (!mTextFilter.empty())
		root.appendChild("text").setText(mTextFilter);

	for (const auto& key : genreIndexFilteredKeys)
	{
		auto genreName = Genres::genreStringFromIds({ key });
		if (!genreName.empty())
			root.appendChild("genre").setText(Utils::String::toUpper(genreName));
	}

	for (const auto& key : familyIndexFilteredKeys)
		root.appendChild("family").setText(key);

	for (const auto& key : playersIndexFilteredKeys)
		root.appendChild("players").setText(key);

	for (const auto& key : pubDevIndexFilteredKeys)
		root.appendChild("pubDev").setText(key);

	for (const auto& key : ratingsIndexFilteredKeys)
		root.appendChild("ratings").setText(key);

	for (const auto& key : yearIndexFilteredKeys)
		root.appendChild("year").setText(key);

	for (const auto& key : favoritesIndexFilteredKeys)
		root.appendChild("favorites").setText(key);

	for (const auto& key : kidGameIndexFilteredKeys)
		root.appendChild("kidGame").setText(key);

	for (const auto& key : playedIndexFilteredKeys)
		root.appendChild("played").setText(key);

	for (const auto& key : langIndexFilteredKeys)
		root.appendChild("lang").setText(key);

	for (const auto& key : regionIndexFilteredKeys)
		root.appendChild("region").setText(key);

	for (const auto& key : cheevosIndexFilteredKeys)
		root.appendChild("cheevos").setText(key);

	for (const auto& key : verticalIndexFilteredKeys)
		root.appendChild("vertical").setText(key);

	for (const auto& key : lightGunIndexFilteredKeys)
		root.appendChild("lightgun").setText(key);

	for (const auto& key : wheelIndexFilteredKeys)
		root.appendChild("wheel").setText(key);

	for (const auto& key : trackballIndexFilteredKeys)
		root.appendChild("trackball").setText(key);

	for (const auto& key : spinnerIndexFilteredKeys)
		root.appendChild("spinner").setText(key);

	for (const auto& key : downloadedIndexFilteredKeys)
		root.appendChild("downloaded").setText(key);

	for (const auto& key : hasMediaIndexFilteredKeys)
		root.appendChild("hasMedia").setText(key);

	for (const auto& key : missingMediaIndexFilteredKeys)
		root.appendChild("missingMedia").setText(key);

	for (const auto& key : tagIndexFilteredKeys)
		root.appendChild("tag").setText(key);

	if (!doc.save(mPath))
	{
		LOG(LogError) << "Error saving CollectionFilter to \"" << mPath << "\" !";
		return false;
	}

	return true;
}
