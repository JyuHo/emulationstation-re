#include "guis/GuiGamelistOptions.h"

#include "SystemData.h"
#include "es_rust.h"
#include "utils/RustTexts.h"
#include "views/gamelist/IGameListView.h"

#include <string>
#include <vector>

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

	const auto files = gamelist->getFileDataEntries();
	std::vector<std::string> names;
	names.reserve(files.size());
	for (auto file : files)
		names.push_back(file->getName());

	const auto views = Utils::RustText::views(names);
	const int letterIndex = es_letters_find({ views.data(), views.size() }, Utils::RustText::view(letter));
	if (letterIndex >= 0)
		gamelist->setCursor(files.at(letterIndex));

	delete this;
}
