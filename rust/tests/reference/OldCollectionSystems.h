#pragma once
#ifndef ES_REFERENCE_OLD_COLLECTION_SYSTEMS_H
#define ES_REFERENCE_OLD_COLLECTION_SYSTEMS_H

// The C++ code of CollectionSystem*.cpp that es-utils/src/collection_systems.rs replaced. The disk is read with
// std::filesystem, without what is hidden, like Utils::FileSystem::getDirContent.

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace OldCollectionSystems
{
	inline std::vector<std::string> split(const std::string& text, char separator, bool skipEmpty)
	{
		std::vector<std::string> parts;
		if (text.empty())
			return parts;

		size_t start = 0;
		while (true)
		{
			const size_t end = text.find(separator, start);
			const std::string part = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
			if (!skipEmpty || !part.empty())
				parts.push_back(part);
			if (end == std::string::npos)
				return parts;
			start = end + 1;
		}
	}

	inline std::string lower(std::string text)
	{
		std::ranges::transform(text, text.begin(), [](unsigned char letter)
		    { return static_cast<char>(std::tolower(letter)); });
		return text;
	}

	inline std::vector<std::string> getDirContent(const std::string& folder)
	{
		std::vector<std::string> content;
		std::error_code error;
		for (const auto& entry : std::filesystem::directory_iterator(folder, error))
			if (!entry.path().filename().string().starts_with("."))
				content.push_back(entry.path().string());
		return content;
	}

	inline std::vector<std::string> systemsFromTheme(const std::string& themePath)
	{
		std::vector<std::string> systems;
		if (std::filesystem::exists(themePath))
		{
			if (std::filesystem::exists(themePath + "/collections.info"))
			{
				std::ifstream file(themePath + "/collections.info");
				for (std::string line; std::getline(file, line);)
				{
					if (line.empty() || line.find('#') == 0 || line.find(';') == 0 || line.find('/') == 0)
						continue;

					systems.push_back(line);
				}
			}

			for (const auto& file : getDirContent(themePath))
			{
				if (!std::filesystem::is_directory(file))
					continue;

				std::string folder = std::filesystem::path(file).filename().string();
				if (std::filesystem::exists(themePath + "/" + folder + "/theme.xml"))
					systems.push_back(folder);
			}

			std::sort(systems.begin(), systems.end());
		}
		return systems;
	}

	inline bool isExtensionHidden(const std::string& setting, const std::string& fileName)
	{
		std::vector<std::string> hiddenExts;
		for (const auto& ext : split(setting, ';', false))
			hiddenExts.push_back("." + lower(ext));

		if (hiddenExts.size() > 0)
		{
			const size_t dot = fileName.find_last_of('.');
			const std::string extlow = dot == std::string::npos ? "" : lower(fileName.substr(dot));
			if (std::find(hiddenExts.cbegin(), hiddenExts.cend(), extlow) != hiddenExts.cend())
				return true;
		}
		return false;
	}

	struct Shown
	{
		bool isCustom;
		bool isPart;
		bool hasTheme;
		bool hasLogo;
		bool showsEmpty;
		bool isEmpty;
		std::string useCustomCollectionsSystemEx;
	};

	enum class Place
	{
		Nowhere,
		Alone,
		Together
	};

	inline Place place(const Shown& shown)
	{
		bool groupableCollection = shown.isCustom;

		if (!shown.isCustom && !shown.hasTheme && shown.isPart)
		{
			if (!shown.hasLogo)
				groupableCollection = true;
		}

		bool addToSystemVector = shown.useCustomCollectionsSystemEx == "false" || (shown.useCustomCollectionsSystemEx != "true" && shown.hasTheme);

		if (!groupableCollection || addToSystemVector)
		{
			if (shown.showsEmpty || !shown.isEmpty)
				return Place::Alone;
			return Place::Nowhere;
		}
		return Place::Together;
	}

	enum class Change
	{
		Same,
		Update,
		Add,
		Remove
	};

	inline Change follow(const std::string& name, bool isThere, bool isFavorite, const std::string& playCount, bool canBeAdded)
	{
		if (isThere)
		{
			if (name == "favorites" && !isFavorite)
				return Change::Remove;
			return Change::Update;
		}

		if ((name == "recent" && playCount > "0" && canBeAdded) ||
		    (name == "favorites" && isFavorite))
			return Change::Add;
		return Change::Same;
	}

	// The setting after a collection was deleted
	inline std::string without(const std::string& setting, const std::string& name)
	{
		std::vector<std::string> customSelected = split(setting, ',', true);

		auto idx = std::find(customSelected.begin(), customSelected.end(), name);
		if (idx == customSelected.cend())
			return setting;

		customSelected.erase(idx);
		std::sort(customSelected.begin(), customSelected.end());

		std::string string;
		for (const auto& selected : customSelected)
			string += (string.length() ? "," : "") + selected;
		return string;
	}
}   // namespace OldCollectionSystems

#endif   // ES_REFERENCE_OLD_COLLECTION_SYSTEMS_H
