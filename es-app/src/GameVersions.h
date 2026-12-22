#pragma once
#ifndef ES_APP_GAME_VERSIONS_H
#define ES_APP_GAME_VERSIONS_H

#include "MetaData.h"
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

class FileData;

// Parent / clone groups, as the gamelists and menus show them (the index lives in FileDataVersions.cpp)
namespace GameVersions
{
	// <parent> and <defaultversion> point to other games: they are neither media nor files of the game
	inline bool isGameLink(MetaDataId id)
	{
		return id == MetaDataId::ParentGame || id == MetaDataId::DefaultVersion;
	}

	void invalidate();

	// The versions of a listing that its group entry hides: one entry per group, its default version when it is listed,
	// else its parent. In a collection, which may hold any versions of a group, else the first listed one.
	std::unordered_set<FileData*> hiddenVersions(const std::vector<FileData*>& items, bool isCollection);

	// True when the cursor entry stands for this game: the same game, or the entry of its group
	bool isEntryOf(FileData* cursor, FileData* game);

	// The parent and its versions, the default version first so that a single press picks it
	std::vector<FileData*> versionsOf(FileData* game);

	// The extensions of the games a <parent> can point to: those of the game's system
	std::set<std::string> parentExtensions(FileData* game);

	std::string label(FileData* version);
	std::string badges(FileData* version);   // favorite, region flag, save states, achievements
}   // namespace GameVersions

#endif   // ES_APP_GAME_VERSIONS_H
