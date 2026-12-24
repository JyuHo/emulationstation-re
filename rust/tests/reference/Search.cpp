// The C++ code that es-utils/src/search.rs replaced: jw_distance and FileFilterIndex::getTextScore.
#include "utils/StringUtil.h"

#include <algorithm>
#include <string>
#include <vector>

static float jw_distance(std::string s1, std::string s2, bool caseSensitive = true)
{
	float m = 0;
	int low, high, range;
	int k = 0, numTrans = 0;

	// Exit early if either are empty
	if (s1.length() == 0 || s2.length() == 0)
	{
		return 0;
	}

	// Convert to lower if case-sensitive is false
	if (caseSensitive == false)
	{
		transform(s1.begin(), s1.end(), s1.begin(), ::tolower);
		transform(s2.begin(), s2.end(), s2.begin(), ::tolower);
	}

	// Exit early if they're an exact match.
	if (s1 == s2)
	{
		return 1;
	}

	range = (std::max(s1.length(), s2.length()) / 2) - 1;
	int s1Matches[65000] = {};
	int s2Matches[65000] = {};

	for (int i = 0; i < (int)s1.length(); i++)
	{

		// Low Value;
		if (i >= range)
		{
			low = i - range;
		}
		else
		{
			low = 0;
		}

		// High Value;
		if (i + range <= (int)s2.length() - 1)
		{
			high = i + range;
		}
		else
		{
			high = s2.length() - 1;
		}

		for (int j = low; j <= high; j++)
		{
			if (s1Matches[i] != 1 && s2Matches[j] != 1 && s1[i] == s2[j])
			{
				m += 1;
				s1Matches[i] = 1;
				s2Matches[j] = 1;
				break;
			}
		}
	}

	// Exit early if no matches were found
	if (m == 0)
	{
		return 0;
	}

	// Count the transpositions.
	for (int i = 0; i < (int)s1.length(); i++)
	{
		if (s1Matches[i] == 1)
		{
			int j;
			for (j = k; j < (int)s2.length(); j++)
			{
				if (s2Matches[j] == 1)
				{
					k = j + 1;
					break;
				}
			}

			if (s1[i] != s2[j])
			{
				numTrans += 1;
			}
		}
	}

	float weight = (m / s1.length() + m / s2.length() + (m - (numTrans / 2)) / m) / 3;
	float l = 0;
	float p = 0.1;
	if (weight > 0.7)
	{
		while (s1[l] == s2[l] && l < 4)
		{
			l += 1;
		}

		weight += l * p * (1 - weight);
	}
	return weight;
}

int oldTextScore(const std::string& name, const std::string& mTextFilter, bool mUseRelevency, bool isChinese)
{
	int textScore = 0;

	if (!mTextFilter.empty())
	{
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
