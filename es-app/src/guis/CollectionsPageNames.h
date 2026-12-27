#pragma once
#ifndef ES_APP_GUIS_COLLECTIONS_PAGE_NAMES_H
#define ES_APP_GUIS_COLLECTIONS_PAGE_NAMES_H

#include "Settings.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

// Writes a setting that is a list of names, once some of the listed ones are chosen. It keeps the names that the page
// does not list, such as the systems of a disk that is not plugged in. True if the setting has changed.
inline bool saveCollectionsPageNames(const std::string& setting, char separator, const std::vector<std::string>& listed, const std::vector<std::string>& chosen)
{
	const auto old = Utils::String::split(Settings::getInstance()->getString(setting), separator, true);
	std::vector<std::string> names = chosen;
	for (const auto& name : old)
		if (std::find(listed.cbegin(), listed.cend(), name) == listed.cend())
			names.push_back(name);

	if (std::set<std::string>(names.cbegin(), names.cend()) == std::set<std::string>(old.cbegin(), old.cend()))
		return false;
	return Settings::getInstance()->setString(setting, Utils::String::join(names, std::string(1, separator)));
}

#endif   // ES_APP_GUIS_COLLECTIONS_PAGE_NAMES_H
