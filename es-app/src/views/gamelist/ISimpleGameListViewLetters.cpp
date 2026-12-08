// Letter jumps of the simple game list view: the entries are reduced to their first letter (or the
// Korean choseong), and the cursor moves to the next or previous one. The favorites filter shares
// the file because both are quick list-level actions.
#include "views/gamelist/ISimpleGameListView.h"

#include "Settings.h"
#include "SystemData.h"
#include "views/ViewController.h"
#include "utils/Randomizer.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <string>
#include <vector>

void ISimpleGameListView::toggleFavoritesFilter()
{
	FileData* cursor = getCursor();
	if (cursor == nullptr)
		return;

	auto system = cursor->getSystem();

	if (system->isGroupChildSystem())
		system = system->getParentGroupSystem();

	auto index = system->getIndex(true);
	if (index == nullptr)
		return;

	static std::vector<std::string> trueFilter = { "TRUE" };

	if (index->getFilter(FilterIndexType::FAVORITES_FILTER) == nullptr)
		index->setFilter(FilterIndexType::FAVORITES_FILTER, &trueFilter);
	else
		index->setFilter(FilterIndexType::FAVORITES_FILTER, nullptr);

	ViewController::get()->reloadGameListView(system);
}

void ISimpleGameListView::moveToRandomGame()
{
	auto list = getFileDataEntries();

	unsigned int total = (int)list.size();
	if (total == 0)
		return;

	int target = Randomizer::random(total);   // (int)Math::round((std::rand() / (float)RAND_MAX) * (total - 1));
	if (target >= 0 && target < (int)total)
		setCursor(list.at(target));
}

bool ISimpleGameListView::moveToLetter(const std::string& letter)
{
	auto files = getFileDataEntries();
	long letterIndex = -1;

	for (int i = files.size() - 1; i >= 0; i--)
	{
		const std::string& name = files.at(i)->getName();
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

	if (letterIndex >= 0)
	{
		setCursor(files.at(letterIndex));
		return true;
	}

	return false;
}

void ISimpleGameListView::moveToLetterByOffset(int offset)
{
	std::vector<std::string> letters = getEntriesLetters();
	if (letters.empty())
		return;

	FileData* game = getCursor();
	if (game == nullptr)
		return;

	const std::string& namecurrent = game->getName();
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

		moveToLetter(letters.at(index));
	}
}

void ISimpleGameListView::moveToNextLetter()
{
	moveToLetterByOffset(1);
}

void ISimpleGameListView::moveToPreviousLetter()
{
	moveToLetterByOffset(-1);
}

std::vector<std::string> ISimpleGameListView::getEntriesLetters()
{
	std::set<std::string> setOfLetters;

	for (auto file : getFileDataEntries())
	{
		if (file->getType() != GAME)
			continue;

		const std::string& name = file->getName();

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
