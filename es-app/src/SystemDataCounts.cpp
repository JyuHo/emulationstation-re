// The systems that are seen, the one that comes after another, and the number of their games.
//
// The numbers of a system are counted once, then kept until updateDisplayedGameCount(). A group shows
// the games of other systems: these ones are not seen. A hidden system can still have its games in the
// collections.
#include "SystemData.h"

#include "es_rust_system_groups.h"
#include "FileData.h"
#include "FileFilterIndex.h"
#include "Gamelist.h"
#include "Settings.h"
#include "utils/Randomizer.h"
#include "utils/RustText.h"
#include "views/UIModeController.h"

using namespace Utils;

// Whether a gamelist.xml has to be written when ES stops
bool SystemData::hasDirtySystems()
{
	bool saveOnExit = !Settings::IgnoreGamelist() && Settings::SaveGamelistsOnExit();
	if (!saveOnExit)
		return false;

	for (unsigned int i = 0; i < sSystemVector.size(); i++)
	{
		SystemData* pData = sSystemVector.at(i);
		if (pData->mIsCollectionSystem)
			continue;

		if (hasDirtyFile(pData))
			return true;
	}

	return false;
}

// Also writes the lists that changed
void SystemData::deleteSystems()
{
	bool saveOnExit = !Settings::IgnoreGamelist() && Settings::SaveGamelistsOnExit();

	for (unsigned int i = 0; i < sSystemVector.size(); i++)
	{
		SystemData* pData = sSystemVector.at(i);
		pData->getRootFolder()->removeVirtualFolders();

		if (saveOnExit && !pData->mIsCollectionSystem)
			updateGamelist(pData);

		delete pData;
	}

	sSystemVector.clear();
	IsManufacturerSupported = false;
}

// Whether the view of the systems shows it: an empty collection is only hidden in the simple modes
bool SystemData::isVisible()
{
	if (mIsCollectionSystem)
	{
		if (mMetadata.name != "favorites" && !UIModeController::getInstance()->isUIModeFull() && getGameCountInfo()->totalGames == 0)
			return false;

		return true;
	}

	if (isGroupChildSystem())
		return false;

	if (!mHidden && !mIsCollectionSystem && (UIModeController::LoadEmptySystems() || getGameCountInfo()->totalGames > 0))
		return true;

	return false;
}

// This system if no other one is visible
SystemData* SystemData::getNeighbor(bool isAfter) const
{
	const auto isVisible = [](void*, size_t place) noexcept
	{ return sSystemVector[place]->isVisible(); };
	const ptrdiff_t place = es_system_neighbor(sSystemVector.size(), std::distance(sSystemVector.cbegin(), getIterator()), isAfter, nullptr, isVisible);
	return place < 0 ? const_cast<SystemData*>(this) : sSystemVector[place];
}

SystemData* SystemData::getNext() const
{
	return getNeighbor(true);
}

SystemData* SystemData::getPrev() const
{
	return getNeighbor(false);
}

// Null if no system is visible
SystemData* SystemData::getRandomSystem()
{
	std::vector<SystemData*> visibleSystems;

	for (const auto& system : sSystemVector)
		if (system->isGameSystem() && system->isVisible())
			visibleSystems.push_back(system);

	if (visibleSystems.empty())
		return nullptr;

	return visibleSystems[Randomizer::random((int)visibleSystems.size())];
}

// Null if the system has no game to show
FileData* SystemData::getRandomGame()
{
	std::vector<FileData*> list = mRootFolder->getFilesRecursive(GAME, true);
	unsigned int total = (int)list.size();
	if (total == 0)
		return nullptr;

	int target = Randomizer::random(total);
	return list.at(target);
}

namespace
{
	// The games to count, with the texts of the one that Rust reads
	struct Counted
	{
		const std::vector<FileData*>& games;
		std::string times;
		std::string seconds;
		std::string last;
	};

	EsPlayedGame readPlayed(void* context, size_t place) noexcept
	{
		Counted& counted = *static_cast<Counted*>(context);
		FileData* game = counted.games[place];
		counted.times = game->getMetadata(MetaDataId::PlayCount);
		counted.seconds = game->getMetadata(MetaDataId::GameTime);
		counted.last = game->getMetadata(MetaDataId::LastPlayed);
		return { game->getFavorite(), game->getHidden(), RustText::view(counted.times), RustText::view(counted.seconds), RustText::view(counted.last) };
	}
}   // namespace

// The games that the filters of the list leave out are only in the total
GameCountInfo* SystemData::getGameCountInfo()
{
	if (mGameCountInfo != nullptr)
		return mGameCountInfo;

	std::vector<FileData*> games = mRootFolder->getFilesRecursive(GAME, true);

	int realTotal = games.size();
	if (mFilterIndex != nullptr)
	{
		auto savedFilter = mFilterIndex;
		mFilterIndex = nullptr;
		realTotal = mRootFolder->getFilesRecursive(GAME, true).size();
		mFilterIndex = savedFilter;
	}

	Counted counted{ games, {}, {}, {} };
	std::string lastPlayed;
	const EsGameTotals totals = es_system_totals(games.size(), &counted, readPlayed, &lastPlayed, RustText::append);

	mGameCountInfo = new GameCountInfo();
	mGameCountInfo->visibleGames = games.size();
	mGameCountInfo->totalGames = realTotal;
	mGameCountInfo->favoriteCount = totals.favorites;
	mGameCountInfo->hiddenCount = totals.hidden;
	mGameCountInfo->playCount = totals.times;
	mGameCountInfo->gamesPlayed = totals.played;
	mGameCountInfo->playTime = totals.seconds;
	mGameCountInfo->lastPlayedDate = lastPlayed;
	if (totals.mostPlayed >= 0)
		mGameCountInfo->mostPlayed = games[totals.mostPlayed]->getName();
	return mGameCountInfo;
}

// The games changed: they are counted again when someone asks
void SystemData::updateDisplayedGameCount()
{
	if (mGameCountInfo != nullptr)
		delete mGameCountInfo;

	mGameCountInfo = nullptr;
}
