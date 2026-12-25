#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_GAME_NAME_H
#define ES_RUST_TESTS_REFERENCE_OLD_GAME_NAME_H

// GameNameFormatter and the letters of ISimpleGameListView before Rust. Only for the tests.
// Two defects are repaired here too: the years of the games sorted by descending date, and the times over a day.

#include "FileSorts.h"
#include "LocaleES.h"
#include "MetaData.h"
#include "math/Misc.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace OldGameName
{
#define FOLDERICON _U("\uF07C ")
#define FAVORITEICON _U("\uF006 ")

#define CHEEVOSICON _U("\uF091")
#define SAVESTATE _U("\uF0C7")
#define MANUAL _U("\uF02D")

#define GUN _U("\uF05B")
#define WHEEL _U("\uF1B9")
#define TRACKBALL _U("\uF111")
#define SPINNER _U("\uF10C")

#define RATINGSTAR _U("\uF005")
#define REMOTEICON _U("\uF0C2")   // cloud : RomM game not downloaded yet
#define SEPARATOR_BEFORE "["
#define SEPARATOR_AFTER "] "

	inline std::map<std::string, std::string> langFlag = {
		{ "au", _U("\uF300") },
		{ "br", _U("\uF301") },
		{ "ca", _U("\uF302") },
		{ "ch", _U("\uF303") },
		{ "de", _U("\uF304") },
		{ "es", _U("\uF305") },
		{ "eu", _U("\uF306") },
		{ "fr", _U("\uF307") },
		{ "gr", _U("\uF308") },
		{ "in", _U("\uF309") },
		{ "it", _U("\uF30A") },
		{ "jp", _U("\uF30B") },
		{ "kr", _U("\uF30C") },
		{ "nl", _U("\uF30D") },
		{ "no", _U("\uF30E") },
		{ "pt", _U("\uF30F") },
		{ "ru", _U("\uF310") },
		{ "sw", _U("\uF311") },
		{ "uk", _U("\uF312") },
		{ "us", _U("\uF313") },
		{ "wr", _U("\uF314") },
		{ "pl", _U("\uF315") }
	};

	inline std::string getLangFlag(const std::string& lang)
	{
		auto it = langFlag.find(lang);
		if (it == langFlag.cend())
			return "";

		return it->second;
	};

	inline std::string valueOrDefault(const std::string& value, const std::string& defaultValue = "Inconnu")
	{
		if (value.empty())
			return defaultValue;

		return value;
	}

	struct Game
	{
		std::string name, system, flag;
		std::function<std::string(MetaDataId)> fields, source;
		std::vector<std::string> tags;
		unsigned int icons, mSortId;
		int mShowFlags, mShowTags;
		bool mShowSystemName, hasVersions, isFavorite, isFolder, showFolderIcon;

		std::string shown() const
		{
			std::string name = this->name;
			bool mShowYear, mShowSystemFirst, mShowSystemAfterYear, mShowGameTime;

			mShowYear =
			    mSortId == FileSorts::RELEASEDATE_ASCENDING ||
			    mSortId == FileSorts::RELEASEDATE_DESCENDING ||
			    mSortId == FileSorts::SYSTEM_RELEASEDATE_ASCENDING ||
			    mSortId == FileSorts::SYSTEM_RELEASEDATE_DESCENDING ||
			    mSortId == FileSorts::RELEASEDATE_SYSTEM_ASCENDING ||
			    mSortId == FileSorts::RELEASEDATE_SYSTEM_DESCENDING;

			mShowSystemFirst =
			    mSortId == FileSorts::SYSTEM_ASCENDING ||
			    mSortId == FileSorts::SYSTEM_DESCENDING ||
			    mSortId == FileSorts::SYSTEM_RELEASEDATE_ASCENDING ||
			    mSortId == FileSorts::SYSTEM_RELEASEDATE_DESCENDING ||
			    mSortId == FileSorts::RELEASEDATE_SYSTEM_ASCENDING ||
			    mSortId == FileSorts::RELEASEDATE_SYSTEM_DESCENDING;

			mShowSystemAfterYear =
			    mSortId == FileSorts::RELEASEDATE_SYSTEM_ASCENDING ||
			    mSortId == FileSorts::RELEASEDATE_SYSTEM_DESCENDING;

			mShowGameTime =
			    mSortId == FileSorts::GAMETIME_ASCENDING ||
			    mSortId == FileSorts::GAMETIME_DESCENDING;

			if (mSortId != FileSorts::FILENAME_ASCENDING && mSortId != FileSorts::FILENAME_DESCENDING)
			{
				if (mSortId == FileSorts::GENRE_ASCENDING || mSortId == FileSorts::GENRE_DESCENDING)
					name = SEPARATOR_BEFORE + valueOrDefault(source(MetaDataId::Genre)) + SEPARATOR_AFTER + name;
				else if (mSortId == FileSorts::TIMESPLAYED_ASCENDING || mSortId == FileSorts::TIMESPLAYED_DESCENDING)
					name = SEPARATOR_BEFORE + valueOrDefault(source(MetaDataId::PlayCount), "0") + SEPARATOR_AFTER + name;
				else if (mSortId == FileSorts::DEVELOPER_ASCENDING || mSortId == FileSorts::DEVELOPER_DESCENDING)
					name = SEPARATOR_BEFORE + valueOrDefault(source(MetaDataId::Developer)) + SEPARATOR_AFTER + name;
				else if (mSortId == FileSorts::PUBLISHER_ASCENDING || mSortId == FileSorts::PUBLISHER_DESCENDING)
					name = SEPARATOR_BEFORE + valueOrDefault(source(MetaDataId::Publisher)) + SEPARATOR_AFTER + name;
				else if (mSortId == FileSorts::NUMBERPLAYERS_ASCENDING || mSortId == FileSorts::NUMBERPLAYERS_DESCENDING)
					name = SEPARATOR_BEFORE + valueOrDefault(source(MetaDataId::Players), "1") + SEPARATOR_AFTER + name;
				else if (mSortId == FileSorts::RATING_ASCENDING || mSortId == FileSorts::RATING_DESCENDING)
				{
					int stars = (int)Math::round(Math::clamp(0.0f, 1.0f, Utils::String::toFloat(source(MetaDataId::Rating))) * 5.0);
					std::string str;
					for (int i = 0; i < stars; i++)
						str += RATINGSTAR;

					name = name + " " + str;
				}
			}

			if (mShowYear)
			{
				if (mShowSystemName && mShowSystemAfterYear)
					name = SEPARATOR_BEFORE + system + SEPARATOR_AFTER + name;

				auto year = Utils::String::toInteger(fields(MetaDataId::ReleaseDate).substr(0, 4));
				if (year >= 1000 && year < 9999)
					name = SEPARATOR_BEFORE + std::to_string(year) + SEPARATOR_AFTER + name;
				else
					name = SEPARATOR_BEFORE + std::string("????") + SEPARATOR_AFTER + name;
			}

			if (mShowGameTime)
			{
				int seconds = atol(fields(MetaDataId::GameTime).c_str());
				if (seconds > 0)
				{
					int h = 0, m = 0, s = 0;
					h = seconds / 3600;
					m = (seconds / 60) % 60;
					s = seconds % 60;

					std::string timeText;
					if (h > 0)
						timeText = Utils::String::format("%02d:%02d:%02d", h, m, s);
					else
						timeText = Utils::String::format("%02d:%02d", m, s);

					name = name + " [" + timeText + "]";
				}
			}

			if (mShowSystemName && !mShowSystemAfterYear)
			{
				if (mShowSystemFirst)
					name = SEPARATOR_BEFORE + system + SEPARATOR_AFTER + name;
				else
					name = name + " [" + system + "]";
			}

			std::string lang;
			if (mShowFlags == 1)
				lang = flag + " ";

			std::vector<std::string> before;
			std::vector<std::string> after;
			if (hasVersions)
				before.push_back(_U("\uF0C5"));

			if ((mShowTags == 0 || mShowTags == 1))
			{
				for (const auto& tag : tags)
				{
					if (mShowTags == 0)
						before.push_back(tag);
					else
						after.push_back(tag);
				}
			}

			if (icons & 1)
				after.push_back(GUN);

			if (icons & 2)
				after.push_back(WHEEL);

			if (icons & 4)
				after.push_back(TRACKBALL);

			if (icons & 8)
				after.push_back(SPINNER);

			if (icons & 16)
				after.push_back(CHEEVOSICON);

			bool saves = icons & 32;
			if (saves)
				after.push_back(SAVESTATE);

			bool manual = icons & 64;
			if (manual)
				after.push_back(MANUAL);

			if (icons & 128)
				after.push_back(REMOTEICON);

			if (mShowFlags == 2)
				after.push_back(flag);

			std::string langAfter = "  " + Utils::String::join(after, " ");

			if (before.size())
			{
				std::string items = Utils::String::join(before, " ");
				name = items + " " + name;
			}

			if (isFavorite)
			{

				return lang + FAVORITEICON + name + langAfter;
			}

			if (isFolder)
			{
				if (showFolderIcon)
					return FOLDERICON + name;

				return name;
			}

			return lang + name + langAfter;
		}
	};

	inline int find(const std::vector<std::string>& files, const std::string& letter)
	{
		long letterIndex = -1;

		for (int i = files.size() - 1; i >= 0; i--)
		{
			const std::string& name = files.at(i);
			if (name.empty())
				continue;

			std::string checkLetter;

			if (Utils::String::isKorean(name.c_str()))
			{
				const char* koreanLetter = nullptr;

				std::string nameChar = name.substr(0, 3);
				if (!Utils::String::splitHangulSyllable(nameChar.c_str(), &koreanLetter) || !koreanLetter)
					continue;   // Korean supports chosung search only.
				else
					checkLetter = std::string(koreanLetter, 3);
			}
			else
			{
				checkLetter = std::string(1, toupper(name[0]));
			}

			if (letterIndex >= 0 && checkLetter != letter)
				break;

			if (checkLetter == letter)
				letterIndex = i;
		}

		return static_cast<int>(letterIndex);
	}

	inline int after(const std::vector<std::string>& letters, const std::string& namecurrent, int offset)
	{
		if (letters.empty())
			return -1;

		std::string curLetter;

		if (Utils::String::isKorean(namecurrent.c_str()))
		{
			const char* koreanLetter = nullptr;

			std::string nameChar = namecurrent.substr(0, 3);
			if (!Utils::String::splitHangulSyllable(nameChar.c_str(), &koreanLetter) || !koreanLetter)
				curLetter = std::string(letters.at(0));   // Korean supports chosung search only. set default.
			else
				curLetter = std::string(koreanLetter, 3);
		}
		else
		{
			curLetter = std::string(1, toupper(namecurrent[0]));
		}

		auto it = std::find(letters.begin(), letters.end(), curLetter);
		if (it != letters.end())
		{
			int index = std::distance(letters.begin(), it) + offset;
			if (index < 0)
				index = letters.size() - 1;
			else if (index >= (int)letters.size())
				index = 0;

			return index;
		}
		return -1;
	}

	inline std::vector<std::string> letters(const std::vector<std::string>& files)
	{
		std::set<std::string> setOfLetters;

		for (const auto& file : files)
		{
			const std::string& name = file;
			if (name.empty())
				continue;   // C++ had a letter for them, that was nothing

			if (Utils::String::isKorean(name.c_str()))
			{
				const char* koreanLetter = nullptr;

				std::string nameChar = name.substr(0, 3);
				if (!Utils::String::splitHangulSyllable(nameChar.c_str(), &koreanLetter) || !koreanLetter)
					continue;

				setOfLetters.insert(std::string(koreanLetter, 3));
			}
			else
			{
				setOfLetters.insert(std::string(1, toupper(name[0])));
			}
		}

		std::vector<std::string> letters(setOfLetters.begin(), setOfLetters.end());
		return letters;
	}

}   // namespace OldGameName

#endif   // ES_RUST_TESTS_REFERENCE_OLD_GAME_NAME_H
