#include "guis/GuiGamelistOptions.h"

#include "SystemData.h"
#include "utils/StringUtil.h"
#include "views/gamelist/IGameListView.h"

#include <cctype>

// Jumping by letter only makes sense on an alphabetical sort, so the list is
// switched back to the first sort type before scanning for the matching entry.
void GuiGamelistOptions::jumpToLetter()
{
	std::string letter = mJumpToLetterList->getSelected();
	IGameListView* gamelist = getGamelist();

	if (mListSort->getSelected() != 0)
	{
		mListSort->selectFirstItem();
		mSystem->setSortId(0);

		FolderData* root = mSystem->getRootFolder();
		if (root != nullptr)
			gamelist->onFileChanged(root, FILE_SORTED);
	}

	// Scan backwards so the cursor lands on the first game of the letter block
	// rather than on the last one.
	long letterIndex = -1;

	auto files = gamelist->getFileDataEntries();
	for (int i = files.size() - 1; i >= 0; i--)
	{
		const std::string& name = files.at(i)->getName();
		if (name.empty())
			continue;

		std::string checkLetter;

		// Korean names are indexed by their initial syllable, not by a Latin
		// letter; other names use their uppercased first byte.
		if (Utils::String::isKorean(name.c_str()))
		{
			const char* koreanLetter = nullptr;

			std::string nameChar = name.substr(0, 3);
			if (!Utils::String::splitHangulSyllable(nameChar.c_str(), &koreanLetter) || !koreanLetter)
				continue;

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
		gamelist->setCursor(files.at(letterIndex));

	delete this;
}
