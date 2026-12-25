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
#include <string>
#include <vector>
#include "utils/RustTexts.h"
#include "es_rust.h"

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

	const std::vector<std::string> trueFilter = { "TRUE" };

	if (!index->isFilteredBy(FilterIndexType::FAVORITES_FILTER))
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

static std::vector<std::string> getNames(const std::vector<FileData*>& files)
{
	std::vector<std::string> names;
	names.reserve(files.size());
	for (auto file : files)
		names.push_back(file->getName());

	return names;
}

bool ISimpleGameListView::moveToLetter(const std::string& letter)
{
	auto files = getFileDataEntries();
	const auto names = getNames(files);
	const auto views = Utils::RustText::views(names);

	const int index = es_letters_find({ views.data(), views.size() }, Utils::RustText::view(letter));
	if (index < 0)
		return false;

	setCursor(files.at(index));
	return true;
}

void ISimpleGameListView::moveToLetterByOffset(int offset)
{
	FileData* game = getCursor();
	if (game == nullptr)
		return;

	const std::vector<std::string> letters = getEntriesLetters();
	const auto views = Utils::RustText::views(letters);
	const std::string name = game->getName();

	const int index = es_letters_after({ views.data(), views.size() }, Utils::RustText::view(name), offset);
	if (index >= 0)
		moveToLetter(letters.at(index));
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
	auto files = getFileDataEntries();
	files.erase(std::remove_if(files.begin(), files.end(), [](FileData* file)
	                { return file->getType() != GAME; }),
	    files.end());

	const auto names = getNames(files);
	const auto views = Utils::RustText::views(names);

	std::vector<std::string> letters;
	es_letters({ views.data(), views.size() }, &letters, Utils::RustText::addItem);
	return letters;
}
