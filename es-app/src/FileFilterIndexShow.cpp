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

	bool keepGoing = false;

	int textScore = 0;

	if (!mTextFilter.empty())
	{
		auto name = game->getSourceFileData()->getName();
		std::string language = SystemConf::getInstance()->get("system.language");
		bool isChinese = (language == "zh_CN" || language == "zh_TW");

		if (!mUseRelevency)
		{
			if (mTextFilter.find(',') == std::string::npos)
			{
				if (Utils::String::containsIgnoreCase(name, mTextFilter))
				{
					textScore = 1;
					keepGoing = true;
				}
				else if (isChinese && Utils::String::containsIgnoreCasePinyin(name, mTextFilter))
				{
					textScore = 2;
					keepGoing = true;
				}
			}
			else
			{
				for (auto token : Utils::String::split(mTextFilter, ',', true))
				{
					if (Utils::String::containsIgnoreCase(name, Utils::String::trim(token)))
					{
						textScore = 1;
						keepGoing = true;
						break;   // score=1 need break
					}
					else if (isChinese && Utils::String::containsIgnoreCasePinyin(name, Utils::String::trim(token)))
					{
						textScore = 2;
						keepGoing = true;
					}
				}
			}
		}
		else
		{
			if (Utils::String::compareIgnoreCase(name, mTextFilter) == 0)
			{
				keepGoing = true;
				textScore = 1;
			}
			else if (Utils::String::startsWithIgnoreCase(name, mTextFilter))
			{
				keepGoing = true;
				textScore = 2;
			}
			else if (mTextFilter.find(' ') == std::string::npos && Utils::String::containsIgnoreCase(name, mTextFilter))
			{
				keepGoing = true;
				textScore = 3;
			}
			else if (mTextFilter.find(' ') != std::string::npos)
			{
				auto simplify = [](const std::string& text)
				{
					auto s = Utils::String::toLower(text);
					s = Utils::String::replace(s, ":", "");
					s = Utils::String::replace(s, ".", "");
					s = Utils::String::replace(s, " - ", " ");
					s = Utils::String::replace(s, "- ", " ");

					std::vector<std::string> ret;

					for (auto v : Utils::String::split(s, ' '))
					{
						if (v.empty() || v.length() <= 2 || v == "and" || v == "not" || v == "for" || v == "the" || v == "les" || v == "des")
							continue;

						ret.push_back(v);
					}

					return ret;
				};

				auto filters = simplify(mTextFilter);
				auto words = simplify(name);

				int commonWords = 0;

				for (int i = 0; i < (int)filters.size(); i++)
				{
					auto filter = filters[i];

					for (auto word : words)
					{
						if (word == filter)
						{
							commonWords++;
							break;
						}
					}
				}

				int continuousWords = 0;
				int maxContinuousWords = 0;
				int wordsAtStart = 0;
				bool countStart = true;

				for (int j = 0; j < (int)words.size(); j++)
				{
					auto word = words[j];

					for (int i = 0; i < (int)filters.size(); i++)
					{
						auto filter = filters[i];

						if (word == filter)
						{
							if (countStart && i == j)
								wordsAtStart++;
							else
								countStart = false;

							continuousWords++;

							if (maxContinuousWords < continuousWords)
								maxContinuousWords = continuousWords;

							j++;

							if (j < (int)words.size())
								word = words[j];
							else
								break;

							continue;
						}
						else
							countStart = false;

						continuousWords = 0;
					}
				}

				if (commonWords > 0)
				{
					if (commonWords > 1 || (commonWords > 0 && filters.size() == 1))
					{
						int sc = ((wordsAtStart * 2) + (maxContinuousWords * 3) + commonWords);
						textScore = 1000 - sc;
						keepGoing = true;
					}
					else
					{
						auto dist = jw_distance(mTextFilter, name, false);
						if (dist > 0.66)
						{
							textScore = 1500 - (500 * dist);
							keepGoing = true;
						}
					}
				}
			}
		}
	}

	bool hasFilter = false;

	for (auto& it : mFilterDecl)
	{
		FilterDataDecl& filterData = it.second;
		if (!(*(filterData.filteredByRef)))
			continue;

		hasFilter = true;

		bool filterValid = false;

		if (filterData.type == HASMEDIA_FILTER)
		{
			auto it = mFilterDecl.find(HASMEDIA_FILTER);
			if (it == mFilterDecl.cend())
				break;

			auto keys = it->second.currentFilteredKeys;
			if (keys == nullptr)
				break;

			for (auto it : *keys)
			{
				if (it == "FALSE" || it == "TRUE")   // Here for Retrocompatibility
				{
					if (game->hasAnyMedia() == (it == "TRUE"))
					{
						filterValid = true;
						break;
					}
				}
				else
				{
					std::string path = game->getMetadata().get(it);
					if (!path.empty() && Utils::FileSystem::exists(path))
					{
						filterValid = true;
						break;
					}
				}
			}
		}
		else if (filterData.type == MISSING_MEDIA_FILTER)
		{
			auto it = mFilterDecl.find(MISSING_MEDIA_FILTER);
			if (it == mFilterDecl.cend())
				break;

			auto keys = it->second.currentFilteredKeys;
			if (keys == nullptr)
				break;

			for (auto it : *keys)
			{
				std::string path = game->getMetadata().get(it);
				if (path.empty() || !Utils::FileSystem::exists(path))
				{
					filterValid = true;
					break;
				}
			}
		}
		else if (filterData.type == GENRE_FILTER)
		{
			for (auto val : Genres::getGenreFiltersNames(&game->getMetadata()))
			{
				if (isKeyBeingFilteredBy(val, filterData.type))
				{
					filterValid = true;
					break;
				}
			}
		}
		else if (filterData.type == PLAYER_FILTER)
		{
			auto range = game->parsePlayersRange();

			if (range.first <= 0 && range.second > 0)
				filterValid = isKeyBeingFilteredBy(std::to_string(range.second), filterData.type);
			else if (range.second > 0)
			{
				auto it = mFilterDecl.find(PLAYER_FILTER);
				if (it != mFilterDecl.cend())
				{
					auto fltKeys = it->second.currentFilteredKeys;
					if (fltKeys != nullptr)
					{
						for (auto flt : *fltKeys)
						{
							int val = Utils::String::toInteger(flt);
							if (range.first <= val && val <= range.second)
							{
								filterValid = true;
								break;
							}
						}
					}
				}
			}
		}
		else
		{
			// try to find a match
			std::string key = getIndexableKey(game, filterData.type, false);

			if (filterData.type == LANG_FILTER || filterData.type == REGION_FILTER || filterData.type == TAG_FILTER)
			{
				for (auto val : Utils::String::split(key, ','))
					if (isKeyBeingFilteredBy(val, filterData.type))
						filterValid = true;
			}
			else
				filterValid = isKeyBeingFilteredBy(key, filterData.type);

			// if we didn't find a match, try for secondary keys - i.e. publisher and dev, or first genre
			if (!filterValid)
			{
				if (!filterData.hasSecondaryKey)
					return 0;

				std::string secKey = getIndexableKey(game, filterData.type, true);
				if (secKey != UNKNOWN_LABEL)
					filterValid = isKeyBeingFilteredBy(secKey, filterData.type);
			}
		}

		// if still nothing, then it's not a match
		if (!filterValid)
			return 0;

		keepGoing = true;
	}

	if (keepGoing && !mTextFilter.empty())
		return textScore;

	if (mTextFilter.empty() && !hasFilter)
		return 0;

	return keepGoing ? 1 : 0;
}
