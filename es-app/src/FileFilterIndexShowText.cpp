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

int FileFilterIndex::getTextScore(FileData* game)
{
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
				}
				else if (isChinese && Utils::String::containsIgnoreCasePinyin(name, mTextFilter))
				{
					textScore = 2;
				}
			}
			else
			{
				for (const auto& token : Utils::String::split(mTextFilter, ',', true))
				{
					if (Utils::String::containsIgnoreCase(name, Utils::String::trim(token)))
					{
						textScore = 1;
						break;   // score=1 need break
					}
					else if (isChinese && Utils::String::containsIgnoreCasePinyin(name, Utils::String::trim(token)))
					{
						textScore = 2;
					}
				}
			}
		}
		else
		{
			if (Utils::String::compareIgnoreCase(name, mTextFilter) == 0)
			{
				textScore = 1;
			}
			else if (Utils::String::startsWithIgnoreCase(name, mTextFilter))
			{
				textScore = 2;
			}
			else if (mTextFilter.find(' ') == std::string::npos && Utils::String::containsIgnoreCase(name, mTextFilter))
			{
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

					for (const auto& v : Utils::String::split(s, ' '))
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
					const auto& filter = filters[i];

					for (const auto& word : words)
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
						const auto& filter = filters[i];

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
					}
					else
					{
						auto dist = jw_distance(mTextFilter, name, false);
						if (dist > 0.66)
						{
							textScore = 1500 - (500 * dist);
						}
					}
				}
			}
		}
	}

	return textScore;
}
