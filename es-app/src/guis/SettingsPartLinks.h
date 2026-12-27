#pragma once
#ifndef ES_APP_GUIS_SETTINGS_PART_LINKS_H
#define ES_APP_GUIS_SETTINGS_PART_LINKS_H

#include "es_rust_settings_page.h"

#include <functional>
#include <map>
#include <string>

// What the rows described in Rust need from their page
struct SettingsPartLinks
{
	std::function<void(EsRowAction)> open;            // what the entries do. Called at once for a row that C++ makes
	std::function<void(const std::string&)> reopen;   // makes the page again: the value of this key has changed
	std::string chosen;                               // the key of the row where the cursor is, if it is not the first one
	std::string prefix;                               // of the keys of the page: "global", a system or a game

	std::map<std::string, std::string> about;   // the descriptions that only the page knows, by key

	// Answers for what only the page knows
	std::function<bool(const EsSettingsNeed&)> has;
};

#endif   // ES_APP_GUIS_SETTINGS_PART_LINKS_H
