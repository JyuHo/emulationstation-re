// The gamelist of a system: when ES changes it, and with which games. Rust reads it and writes it.
#include "Gamelist.h"
#include "GamelistHost.h"

#include "FileData.h"
#include "Settings.h"
#include "SystemData.h"

#include <vector>

namespace
{
	bool hasOwnGames(SystemData* system)
	{
		return system->isGameSystem() && !system->isCollection();
	}

	// All the games and the folders, even those that are not shown
	std::vector<FileData*> allFiles(SystemData* system)
	{
		return system->getRootFolder()->getFilesRecursive(GAME | FOLDER, false, nullptr, false);
	}

	// The games and the folders that changed since they were read or saved
	std::vector<FileData*> changedFiles(SystemData* system)
	{
		std::vector<FileData*> changed;
		for (FileData* file : allFiles(system))
			if (file->getSystem() == system && file->getMetadata().wasChanged())
				changed.push_back(file);
		return changed;
	}
}   // namespace

void updateGamelist(SystemData* system)
{
	if (system == nullptr || Settings::IgnoreGamelist() || !hasOwnGames(system) || (!Settings::HiddenSystemsShowGames() && system->isHidden()))
		return;

	es_gamelists_update(Gamelists(system).get(), GamelistGames(changedFiles(system)).get());
}

void cleanupGamelist(SystemData* system)
{
	if (!hasOwnGames(system) || (!Settings::HiddenSystemsShowGames() && !system->isVisible()))
		return;

	es_gamelists_clean(Gamelists(system).get(), GamelistGames(changedFiles(system)).get(), GamelistGames(allFiles(system)).get());
}
