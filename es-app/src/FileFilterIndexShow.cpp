#include "FileFilterIndex.h"

float jw_distance(std::string s1, std::string s2, bool caseSensitive = true);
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

int FileFilterIndex::showFile(FileData* game)
{
	// this shouldn't happen, but just in case let's get it out of the way
	if (!isFiltered())
		return 1;

	// if folder, needs further inspection - i.e. see if folder contains at least one element
	// that should be shown
	if (game->getType() == FOLDER)
	{
		std::vector<FileData*> children = ((FolderData*)game)->getChildren();
		// iterate through all of the children, until there's a match

		for (std::vector<FileData*>::const_iterator it = children.cbegin(); it != children.cend(); ++it)
			if (showFile(*it))
				return 1;

		return 0;
	}

	int textScore = getTextScore(game);
	bool keepGoing = textScore > 0;

	bool hasFilter = false;
	for (auto& decl : mFilterDecl)
	{
		if (*(decl.second.filteredByRef))
		{
			hasFilter = true;
			break;
		}
	}

	if (hasFilter && !passesActiveFilters(game))
		return 0;

	if (hasFilter)
		keepGoing = true;

	if (keepGoing && !mTextFilter.empty())
		return textScore;

	// a collection that is only limited to some systems: it has all their games
	if (mTextFilter.empty() && !hasFilter)
		return 1;

	return keepGoing ? 1 : 0;
}
