#pragma once
#ifndef ES_REFERENCE_OLD_SYSTEM_GROUPS_H
#define ES_REFERENCE_OLD_SYSTEM_GROUPS_H

// The C++ code of SystemData that es-utils/src/system_groups.rs replaced: createGroupedSystems, getAllGroupNames, getNext,
// getPrev, getGameCountInfo and loadSystem. The systems and the games are simple structures, and the groups are only written down.

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <strings.h>
#include <vector>

namespace old_groups
{
	struct System
	{
		std::string name;
		std::string group;
		bool isCollection = false;
		bool isGroup = false;
		bool isUngrouped = false;
		bool isVisible = false;
	};

	// One line for each thing that is done
	inline std::vector<std::string> createGroupedSystems(const std::vector<System>& systems, const std::set<std::string>& hiddenSystems, bool hideUniqueGroups)
	{
		std::vector<std::string> parents;
		std::vector<std::string> alone;
		std::vector<std::string> groups;
		std::map<std::string, std::vector<size_t>> map;

		for (size_t i = 0; i < systems.size(); i++)
		{
			const System& sys = systems[i];
			if (sys.isCollection || sys.group.empty())
				continue;

			if (sys.isUngrouped)
				continue;

			if (sys.name == sys.group)
			{
				parents.push_back("parent " + std::to_string(i));
				continue;
			}
			else if (hiddenSystems.find(sys.name) != hiddenSystems.cend())
				continue;

			map[sys.group].push_back(i);
		}

		for (const auto& item : map)
		{
			// Don't group if system count is only 1
			if (item.second.size() == 1 && hideUniqueGroups)
			{
				const bool exists = std::any_of(systems.cbegin(), systems.cend(), [&item](const System& sys)
				    { return strcasecmp(sys.name.c_str(), item.first.c_str()) == 0; });
				if (!exists)
				{
					alone.push_back("alone " + std::to_string(item.second[0]));
					continue;
				}
			}

			int existing = -1;
			for (size_t i = 0; i < systems.size(); i++)
			{
				if (systems[i].name == item.first)
				{
					existing = static_cast<int>(i);
					break;
				}
			}

			std::string line = "group " + item.first + " " + std::to_string(existing);
			if (hiddenSystems.find(item.first) != hiddenSystems.cend())
				line += " hidden";
			for (const size_t child : item.second)
				line += " " + std::to_string(child);
			groups.push_back(line);
		}

		parents.insert(parents.end(), alone.cbegin(), alone.cend());
		parents.insert(parents.end(), groups.cbegin(), groups.cend());
		return parents;
	}

	inline std::set<std::string> getAllGroupNames(const std::vector<System>& systems, const std::set<std::string>& hiddenSystems)
	{
		std::set<std::string> names;
		for (const auto& sys : systems)
		{
			std::string name;
			if (sys.isGroup)
				name = sys.name;
			else if (!sys.group.empty())
				name = sys.group;

			if (!name.empty() && hiddenSystems.find(name) == hiddenSystems.cend())
				names.insert(name);
		}
		return names;
	}

	// Only with a visible system: it never ended without one
	inline ptrdiff_t getNext(const std::vector<System>& systems, size_t from)
	{
		auto it = systems.cbegin() + static_cast<ptrdiff_t>(from);
		do
		{
			it++;
			if (it == systems.cend())
				it = systems.cbegin();
		} while (!it->isVisible);
		return it - systems.cbegin();
	}

	inline ptrdiff_t getPrev(const std::vector<System>& systems, size_t from)
	{
		auto it = systems.crbegin() + static_cast<ptrdiff_t>(systems.size() - 1 - from);
		do
		{
			it++;
			if (it == systems.crend())
				it = systems.crbegin();
		} while (!it->isVisible);
		return static_cast<ptrdiff_t>(systems.size()) - 1 - (it - systems.crbegin());
	}

	// What loadSystem did before it made the system: 0 to load it, 1 to make its folder, 2 without a name, folder, extension or
	// command, 3 without its folder
	template<typename Generic, typename Canonical>
	int checkSystem(const std::string& name, std::string& path, const std::string& command, bool hasExtensions, const std::string& home, bool needsFolder, bool exists, Generic generic, Canonical canonical)
	{
		path = generic(path);
		if (!path.empty() && path[0] == '~')
			path = canonical(home + path.substr(1));

		if (name.empty() || path.empty() || !hasExtensions || command.empty())
			return 2;

		if (needsFolder && !exists)
			return path.compare(0, home.size() + 1, home + "/") == 0 ? 1 : 3;
		return 0;
	}

	struct Game
	{
		bool favorite = false;
		bool hidden = false;
		std::string playCount;
		std::string gameTime;
		std::string lastPlayed;
	};

	struct Counts
	{
		int favoriteCount = 0;
		int hiddenCount = 0;
		int gamesPlayed = 0;
		int playCount = 0;
		long playTime = 0;
		ptrdiff_t mostPlayed = -1;
		std::string lastPlayedDate;
	};

	template<typename ToInteger>
	Counts getGameCountInfo(const std::vector<Game>& games, ToInteger toInteger)
	{
		Counts info;
		int mostPlayCount = 0;
		long gameTime = 0;
		ptrdiff_t mostCountPlayed = -1;

		for (size_t i = 0; i < games.size(); i++)
		{
			const Game& game = games[i];
			if (game.favorite)
				info.favoriteCount++;

			if (game.hidden)
				info.hiddenCount++;

			int playCount = toInteger(game.playCount);
			if (playCount > 0)
			{
				info.gamesPlayed++;
				info.playCount += playCount;

				if (playCount > mostPlayCount)
				{
					mostCountPlayed = static_cast<ptrdiff_t>(i);
					mostPlayCount = playCount;
				}
			}

			long seconds = toInteger(game.gameTime);
			if (seconds > 0)
			{
				info.playTime += seconds;

				if (seconds > gameTime)
				{
					info.mostPlayed = static_cast<ptrdiff_t>(i);
					gameTime = seconds;
				}
			}

			if (!game.lastPlayed.empty() && game.lastPlayed > info.lastPlayedDate)
				info.lastPlayedDate = game.lastPlayed;
		}

		if (info.mostPlayed < 0 && mostCountPlayed >= 0)
			info.mostPlayed = mostCountPlayed;
		return info;
	}
}   // namespace old_groups

#endif   // ES_REFERENCE_OLD_SYSTEM_GROUPS_H
