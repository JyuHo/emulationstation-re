#pragma once
#ifndef ES_CORE_THEME_SET_RUST_H
#define ES_CORE_THEME_SET_RUST_H

// Calls the theme set rules of Rust with the map of ThemeData::getThemeSets.
// The scan of the folders and the Settings stay in ThemeDataThemeSet.cpp.

#include "ThemeData.h"
#include "es_rust_theme_set.h"
#include "utils/RustText.h"

#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace ThemeSetRust
{
	struct Selected
	{
		bool found = false;
		bool changed = false;
		std::string name;
		std::string path;
	};

	inline bool hidden(const std::string& name)
	{
		return es_theme_set_hidden(Utils::RustText::view(name));
	}

	inline Selected select(const std::map<std::string, ThemeSet>& sets, const std::string& setting, const std::string& system)
	{
		Selected selected;
		if (sets.empty())
			return selected;

		std::vector<EsText> names;
		names.reserve(sets.size());
		for (const auto& [name, set] : sets)
			names.push_back(Utils::RustText::view(name));

		const EsThemeSetChoice choice = es_theme_set_choose({ names.data(), names.size() }, Utils::RustText::view(setting));
		if (!choice.found)
			return selected;

		auto set = sets.cbegin();
		std::advance(set, choice.index);
		selected.found = true;
		selected.changed = choice.changed;
		selected.name = set->first;
		es_theme_set_path(Utils::RustText::view(set->second.path), Utils::RustText::view(system), &selected.path, Utils::RustText::append);
		return selected;
	}
}   // namespace ThemeSetRust

#endif   // ES_CORE_THEME_SET_RUST_H
