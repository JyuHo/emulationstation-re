#pragma once
#ifndef ES_TESTS_OLD_FILE_SORTS_H
#define ES_TESTS_OLD_FILE_SORTS_H

// The C++ code that es-utils/src/game_order.rs replaced: the comparisons of FileSorts.cpp, and how FolderData used
// them.

#include "MetaData.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <string>
#include <vector>

namespace OldFileSorts
{
	inline bool ignoresArticles = false;

	struct OldGame
	{
		MetaDataList metadata{ GAME_METADATA };
		std::string name;
		std::string system;
		std::string created;
		bool isFolder = false;
		bool isFavorite = false;
		int score = 0;

		const MetaDataList& getMetadata() const { return metadata; }
		std::string getName() const { return name; }
		std::string getSystemName() const { return system; }
		const OldGame* getSourceOldGame() const { return this; }
		std::string getSortName() const
		{
			const std::string sortName = metadata.get(MetaDataId::SortName);
			return sortName.empty() ? name : sortName;
		}
	};

	inline std::string stripLeadingArticle(const std::string &string, const std::vector<std::string> &articles);

	//returns if file1 should come before file2
	inline bool compareName(const OldGame* file1, const OldGame* file2)
	{
		// we compare the actual metadata name, as collection files have the system appended which messes up the order
		const std::string& name1 = file1->getSortName();
		const std::string& name2 = file2->getSortName();

		if (ignoresArticles)
		{
			const auto articles = Utils::String::commaStringToVector("A,AN,THE");
			auto name1a = stripLeadingArticle(name1, articles);
			auto name2a = stripLeadingArticle(name2, articles);

			return Utils::String::compareIgnoreCase(name1a, name2a) < 0;
		}

		return Utils::String::compareIgnoreCase(name1, name2) < 0;
	}

	inline std::string stripLeadingArticle(const std::string &string, const std::vector<std::string> &articles)
	{
		const auto candidate = Utils::String::trim(string);
		const auto index = candidate.find_first_of(" \t\r\n");
		if (index == std::string::npos)
		{
			return string;
		}
		const auto maybeArticle = candidate.substr(0, index);
		for (auto &article: articles)
		{
			if (Utils::String::compareIgnoreCase(article, maybeArticle) == 0)
			{
				return Utils::String::trim(candidate.substr(article.length()));
			}
		}
		return string;
	}

	inline bool compareRating(const OldGame* file1, const OldGame* file2)
	{
		return file1->getMetadata().getFloat(MetaDataId::Rating) < file2->getMetadata().getFloat(MetaDataId::Rating);
	}

	inline bool compareTimesPlayed(const OldGame* file1, const OldGame* file2)
	{
		//only games have playcount metadata
		if (file1->getMetadata().getType() == GAME_METADATA && file2->getMetadata().getType() == GAME_METADATA)
			return (file1)->getMetadata().getInt(MetaDataId::PlayCount) < (file2)->getMetadata().getInt(MetaDataId::PlayCount);

		return false;
	}

	inline bool compareGameTime(const OldGame* file1, const OldGame* file2)
	{
		//only games have playcount metadata
		if (file1->getMetadata().getType() == GAME_METADATA && file2->getMetadata().getType() == GAME_METADATA)
			return (file1)->getMetadata().getInt(MetaDataId::GameTime) < (file2)->getMetadata().getInt(MetaDataId::GameTime);

		return false;
	}

	inline bool compareLastPlayed(const OldGame* file1, const OldGame* file2)
	{
		// since it's stored as an ISO string (YYYYMMDDTHHMMSS), we can compare as a string
		// as it's a lot faster than the time casts and then time comparisons
		return (file1)->getMetadata().get(MetaDataId::LastPlayed) < (file2)->getMetadata().get(MetaDataId::LastPlayed);
	}

	inline bool compareNumPlayers(const OldGame* file1, const OldGame* file2)
	{
		return (file1)->getMetadata().getInt(MetaDataId::Players) < (file2)->getMetadata().getInt(MetaDataId::Players);
	}

	inline bool compareSystemReleaseYear(const OldGame* file1, const OldGame* file2)
	{
		std::string system1 = ((OldGame*)file1)->getSourceOldGame()->getSystemName();
		std::string system2 = ((OldGame*)file2)->getSourceOldGame()->getSystemName();

		if (system1 == system2)
		{
			std::string year1 = file1->getMetadata().get(MetaDataId::ReleaseDate).substr(0, 4);
			std::string year2 = file2->getMetadata().get(MetaDataId::ReleaseDate).substr(0, 4);

			if (year1 == year2)
				return Utils::String::compareIgnoreCase(((OldGame*)file1)->getName(), ((OldGame*)file2)->getName()) < 0;

			return year1 < year2;
		}
		return Utils::String::compareIgnoreCase(system1, system2) < 0;
	}

	inline bool compareReleaseYearSystem(const OldGame* file1, const OldGame* file2)
	{
		std::string year1 = file1->getMetadata().get(MetaDataId::ReleaseDate).substr(0, 4);
		std::string year2 = file2->getMetadata().get(MetaDataId::ReleaseDate).substr(0, 4);

		if (year1 == year2)
		{
			std::string system1 = ((OldGame*)file1)->getSourceOldGame()->getSystemName();
			std::string system2 = ((OldGame*)file2)->getSourceOldGame()->getSystemName();

			if (system1 == system2)
				return Utils::String::compareIgnoreCase(((OldGame*)file1)->getName(), ((OldGame*)file2)->getName()) < 0;

			return Utils::String::compareIgnoreCase(system1, system2) < 0;
		}

		return year1 < year2;
	}

	inline bool compareReleaseDate(const OldGame* file1, const OldGame* file2)
	{
		// since it's stored as an ISO string (YYYYMMDDTHHMMSS), we can compare as a string
		// as it's a lot faster than the time casts and then time comparisons
		return (file1)->getMetadata().get(MetaDataId::ReleaseDate) < (file2)->getMetadata().get(MetaDataId::ReleaseDate);
	}

	inline bool compareFileCreationDate(const OldGame* file1, const OldGame* file2)
	{
		// As this sort mode is rarely used, don't care about storing date, always ask the file system
		auto dt1 = file1->created;
		auto dt2 = file2->created;
		return dt1 < dt2;
	}

	inline bool compareGenre(const OldGame* file1, const OldGame* file2)
	{
		std::string genre1 = file1->getMetadata().get(MetaDataId::Genre);
		std::string genre2 = file2->getMetadata().get(MetaDataId::Genre);
		return Utils::String::compareIgnoreCase(genre1, genre2) < 0;
	}

	inline bool compareDeveloper(const OldGame* file1, const OldGame* file2)
	{
		std::string developer1 = file1->getMetadata().get(MetaDataId::Developer);
		std::string developer2 = file2->getMetadata().get(MetaDataId::Developer);
		return Utils::String::compareIgnoreCase(developer1, developer2) < 0;
	}

	inline bool comparePublisher(const OldGame* file1, const OldGame* file2)
	{
		std::string publisher1 = file1->getMetadata().get(MetaDataId::Publisher);
		std::string publisher2 = file2->getMetadata().get(MetaDataId::Publisher);
		return Utils::String::compareIgnoreCase(publisher1, publisher2) < 0;
	}

	inline bool compareSystem(const OldGame* file1, const OldGame* file2)
	{
		std::string system1 = ((OldGame*)file1)->getSourceOldGame()->getSystemName();
		std::string system2 = ((OldGame*)file2)->getSourceOldGame()->getSystemName();
		return Utils::String::compareIgnoreCase(system1, system2) < 0;		
	}

	typedef bool ComparisonFunction(const OldGame* a, const OldGame* b);

	// In the order of FileSorts::SortId: each one is ascending, then descending
	inline ComparisonFunction* const COMPARISONS[] = { compareName, compareRating, compareTimesPlayed, compareLastPlayed, compareNumPlayers, compareReleaseDate,
		compareGenre, compareDeveloper, comparePublisher, compareSystem, compareFileCreationDate, compareGameTime, compareSystemReleaseYear, compareReleaseYearSystem };

	inline void sort(std::vector<const OldGame*>& games, unsigned int sortId, bool favoritesFirst, bool foldersFirst)
	{
		const auto comparison = COMPARISONS[sortId / 2];
		const bool ascending = sortId % 2 == 0;
		std::stable_sort(games.begin(), games.end(), [=](const OldGame* file1, const OldGame* file2) -> bool
		    {
				if (favoritesFirst && file1->isFavorite != file2->isFavorite)
					return file1->isFavorite;

				if (foldersFirst && file1->isFolder != file2->isFolder)
					return file1->isFolder;

				return comparison(file1, file2) == ascending; });
	}

	// The equal games had no order: std::sort was not stable
	inline void sortByScore(std::vector<const OldGame*>& games, unsigned int sortId)
	{
		const auto comparison = COMPARISONS[sortId / 2];
		std::stable_sort(games.begin(), games.end(), [=](const OldGame* file1, const OldGame* file2) -> bool
		    {
				if (file1->score != file2->score)
					return file1->score < file2->score;

				return comparison(file1, file2); });
	}
}   // namespace OldFileSorts

#endif   // ES_TESTS_OLD_FILE_SORTS_H
