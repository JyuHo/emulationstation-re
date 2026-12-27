#pragma once
#ifndef ES_APP_FILE_SORTS_H
#define ES_APP_FILE_SORTS_H

#include "FileData.h"
#include <map>
#include <string>
#include <vector>

namespace FileSorts
{
	enum SortId : unsigned int
	{
		FILENAME_ASCENDING = 0,
		FILENAME_DESCENDING = 1,
		RATING_ASCENDING = 2,
		RATING_DESCENDING = 3,
		TIMESPLAYED_ASCENDING = 4,
		TIMESPLAYED_DESCENDING = 5,
		LASTPLAYED_ASCENDING = 6,
		LASTPLAYED_DESCENDING = 7,
		NUMBERPLAYERS_ASCENDING = 8,
		NUMBERPLAYERS_DESCENDING = 9,
		RELEASEDATE_ASCENDING = 10,
		RELEASEDATE_DESCENDING = 11,
		GENRE_ASCENDING = 12,
		GENRE_DESCENDING = 13,
		DEVELOPER_ASCENDING = 14,
		DEVELOPER_DESCENDING = 15,
		PUBLISHER_ASCENDING = 16,
		PUBLISHER_DESCENDING = 17,
		SYSTEM_ASCENDING = 18,
		SYSTEM_DESCENDING = 19,
		FILECREATION_DATE_ASCENDING = 20,
		FILECREATION_DATE_DESCENDING = 21,
		GAMETIME_ASCENDING = 22,
		GAMETIME_DESCENDING = 23,

		SYSTEM_RELEASEDATE_ASCENDING = 24,
		SYSTEM_RELEASEDATE_DESCENDING = 25,
		RELEASEDATE_SYSTEM_ASCENDING = 26,
		RELEASEDATE_SYSTEM_DESCENDING = 27
	};

	struct SortType
	{
		int id;
		bool ascending;
		std::string description;
		std::string icon;

		SortType(int sortId, bool sortAscending, const std::string& sortDescription, const std::string& iconId = "")
		    : id(sortId), ascending(sortAscending), description(sortDescription), icon(iconId) {}
	};

	class Singleton
	{
	public:
		Singleton();
	
		std::vector<SortType> mSortTypes;
	};

	void reset();
	SortType getSortType(int sortId);
	const std::vector<SortType>& getSortTypes();

	struct Rules
	{
		bool favoritesFirst = false;
		bool foldersFirst = false;
		const std::map<FileData*, int>* scores = nullptr;   // of a search: the lowest ones are first, then the sort, always ascending
	};

	// The equal files stay in their order, or in the opposite one if the sort is descending. An unknown sort is by name
	void sort(std::vector<FileData*>& files, unsigned int sortId, const Rules& rules);
};
#endif // ES_APP_FILE_SORTS_H
