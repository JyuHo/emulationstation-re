#pragma once
#ifndef ES_TESTS_OLD_VERSIONS_H
#define ES_TESTS_OLD_VERSIONS_H

// The C++ code that es-utils/src/game_versions.rs replaced, from FileDataVersions.cpp and GameVersions.cpp

#include <algorithm>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace OldVersions
{
	struct System
	{
		bool isArcade = false;
		std::string mStartPath;
		std::set<std::string> mSearchExtensions;
	};

	// What the versions read in a FileData
	struct Game
	{
		std::string path;
		std::string parentPath;
		std::string cloneOf;   // MameNames::getCloneOf
		const System* system = nullptr;

		Game* parent = nullptr;   // of the group: the game itself without one
		Game* defaultVersion = nullptr;   // of the group of this parent
	};

	inline Game* findArcadeParent(Game* game, const std::unordered_map<std::string, Game*>& gamesByPath)
	{
		if (!game->system->isArcade || game->cloneOf.empty())
			return nullptr;

		std::string parentPath = game->system->mStartPath + "/";
		parentPath += game->cloneOf;
		for (const auto& ext : game->system->mSearchExtensions)
		{
			auto it = gamesByPath.find(parentPath + ext);
			if (it != gamesByPath.cend())
				return it->second;
		}

		return nullptr;
	}

	inline Game* resolveParentGame(Game* game, const std::unordered_map<std::string, Game*>& gamesByPath)
	{
		// An explicit <parent> wins, even when it can't be found
		std::string parent = game->parentPath;
		if (parent.empty())
			return findArcadeParent(game, gamesByPath);

		auto it = gamesByPath.find(parent);
		return it != gamesByPath.cend() ? it->second : nullptr;
	}

	// FolderData::getParentChildIndex
	inline std::unordered_map<const Game*, Game*> parentsOf(const std::vector<Game*>& games)
	{
		std::unordered_map<std::string, Game*> gamesByPath;
		gamesByPath.reserve(games.size());
		for (auto game : games)
			gamesByPath.emplace(game->path, game);

		std::unordered_map<const Game*, Game*> parentOf;
		for (auto game : games)
		{
			Game* parent = resolveParentGame(game, gamesByPath);
			if (parent == nullptr || parent == game)
				continue;

			parentOf[game] = parent;
		}
		return parentOf;
	}

	// The version a listing shows for a group, or nullptr when the group stays hidden there
	inline Game* shownVersion(Game* parent, const std::vector<Game*>& listed, bool isCollection)
	{
		auto isListed = [&listed](Game* version)
		{ return std::find(listed.cbegin(), listed.cend(), version) != listed.cend(); };

		Game* defaultVersion = parent->defaultVersion;

		// In a game system, versions listed away from their parent (another folder) stay hidden: the parent's folder shows the group
		if (isListed(defaultVersion) && (isCollection || isListed(parent)))
			return defaultVersion;
		if (isListed(parent))
			return parent;

		return isCollection ? listed.front() : nullptr;
	}

	// GameVersions::hiddenVersions
	inline std::unordered_set<Game*> hiddenVersions(const std::vector<Game*>& items, bool isCollection)
	{
		std::unordered_set<Game*> hidden;
		std::vector<Game*> parents;
		std::unordered_map<Game*, std::vector<Game*>> listedVersions;
		for (auto source : items)
		{
			auto& listed = listedVersions[source->parent];
			if (listed.empty())
				parents.push_back(source->parent);
			listed.push_back(source);
		}

		for (auto parent : parents)
		{
			const auto& listed = listedVersions[parent];
			Game* shown = shownVersion(parent, listed, isCollection);
			for (auto version : listed)
				if (version != shown)
					hidden.insert(version);
		}

		return hidden;
	}
}   // namespace OldVersions

#endif   // ES_TESTS_OLD_VERSIONS_H
