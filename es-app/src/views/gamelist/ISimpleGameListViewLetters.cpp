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
#include "es_rust_ui_final_views.h"

namespace
{
	void addLetter(void* out, EsText letter) noexcept
	{
		static_cast<std::vector<std::string>*>(out)->push_back(Utils::RustText::text(letter));
	}
}   // namespace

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

	if (es_final_favorites_filter(index->isFilteredBy(FilterIndexType::FAVORITES_FILTER)) == EsFinalFilterOperation::Set)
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

	const int target = es_final_random_index(list.size(), Randomizer::random(total));
	if (target >= 0)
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
	const std::vector<FileData*> files = getFileDataEntries();
	std::vector<std::string> names;
	names.reserve(files.size());
	for (FileData* file : files)
		names.push_back(file->getName());
	std::vector<EsFinalGameLetterEntry> entries;
	entries.reserve(files.size());
	for (size_t i = 0; i < files.size(); i++)
		entries.push_back({ Utils::RustText::view(names[i]), files[i]->getType() == GAME });

	std::vector<std::string> letters;
	es_final_letters_of_games(entries.data(), entries.size(), &letters, addLetter);
	return letters;
}
