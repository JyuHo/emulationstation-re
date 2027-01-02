// The recovery files: a game that changes has its own file until ES writes the gamelist of its system. Rust writes them.
#include "Gamelist.h"
#include "GamelistHost.h"

#include "FileData.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/RustText.h"

#include <string>

using Utils::RustText::view;

bool hasDirtyFile(SystemData* system)
{
	if (system == nullptr || !system->isGameSystem() || (!Settings::HiddenSystemsShowGames() && !system->isVisible()))
		return false;

	for (FileData* file : system->getRootFolder()->getFilesRecursive(GAME | FOLDER))
		if (file->getMetadata().wasChanged())
			return true;
	return false;
}

bool saveToGamelistRecovery(FileData* file)
{
	SystemData* system = file->getSourceFileData()->getSystem();
	if (!Settings::getInstance()->getBool("SaveGamelistsOnExit") || (!Settings::HiddenSystemsShowGames() && !system->isVisible()))
		return false;

	return es_gamelists_keep_game(Gamelists(system).get(), GamelistGames({ file }).get().items, system->getGamelistHash());
}

bool removeFromGamelistRecovery(FileData* file)
{
	const SystemData* system = file->getSourceFileData()->getSystem();
	return system != nullptr && es_gamelists_forget_game(Gamelists(system).get(), view(file->getPath()));
}

bool saveToXml(FileData* file, const std::string& fileName, bool fullPaths)
{
	SystemData* system = file->getSourceFileData()->getSystem();
	return system != nullptr && es_gamelists_write_game(Gamelists(system).get(), GamelistGames({ file }).get().items, view(fileName), system->getGamelistHash(), fullPaths);
}
