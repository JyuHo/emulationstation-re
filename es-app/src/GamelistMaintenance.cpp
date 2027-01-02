// The repairs that the player asks for: the gamelist without what has no file any more, and the games as if nobody had played
#include "Gamelist.h"
#include "GamelistHost.h"

#include "FileData.h"
#include "Settings.h"
#include "SystemData.h"

void packGamelist(SystemData* system)
{
	if (system->isGameSystem() && !system->isCollection())
		es_gamelists_pack(Gamelists(system).get());
}

void resetGamelistUsageData(SystemData* system)
{
	if (!system->isGameSystem() || system->isCollection() || (!Settings::HiddenSystemsShowGames() && !system->isVisible()))
		return;

	for (FileData* game : system->getRootFolder()->getFilesRecursive(GAME | FOLDER, false, nullptr, false))
		if (game->getType() != FOLDER)
			for (const MetaDataId field : { MetaDataId::GameTime, MetaDataId::PlayCount, MetaDataId::LastPlayed })
				game->setMetadata(field, "");
}
