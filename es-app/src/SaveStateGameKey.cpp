#include "SaveStateConfigFile.h"

#include "FileData.h"
#include "GameIdentity.h"
#include "N3dsRom.h"
#include "N64Identity.h"
#include "utils/FileSystemUtil.h"

std::string SaveStateConfig::getGameKey(FileData* game)
{
	if (game == nullptr)
		return "";

	if (gameKey == "dolphin")
		return GameIdentity::dolphinGameId(game->getPath());

	if (gameKey == "ps2")
		return GameIdentity::ps2Serial(game->getPath());

	if (gameKey == "ps1")
		return GameIdentity::ps1Serial(game->getPath());

	if (gameKey == "psp")
		return GameIdentity::pspStatePrefix(game->getPath());

	if (gameKey == "n64prefix")
		return N64Identity::statePrefix(game->getPath());

	if (gameKey == "n64name")
		return N64Identity::stateName(game->getPath());

	if (gameKey == "3ds")
	{
		std::string id;
		return N3dsRom::programId(game->getPath(), id) ? id : "";
	}

	return nofileextension ? Utils::FileSystem::getStem(game->getPath()) : Utils::FileSystem::getFileName(game->getPath());
}
