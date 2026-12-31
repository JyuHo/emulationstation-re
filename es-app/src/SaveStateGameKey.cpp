#include "SaveStateConfigFile.h"

#include "FileData.h"
#include "GameIdentity.h"
#include "N64Identity.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

std::string SaveStateConfig::getGameKey(FileData* game)
{
	if (game == nullptr)
		return "";

	switch (static_cast<EsStateGameKey>(es_state_game_key_kind(Utils::RustText::view(gameKey))))
	{
	case ES_STATE_GAME_KEY_DOLPHIN:
		return GameIdentity::dolphinGameId(game->getPath());
	case ES_STATE_GAME_KEY_PS2:
		return GameIdentity::ps2Serial(game->getPath());
	case ES_STATE_GAME_KEY_PS1:
		return GameIdentity::ps1Serial(game->getPath());
	case ES_STATE_GAME_KEY_PSP:
		return GameIdentity::pspStatePrefix(game->getPath());
	case ES_STATE_GAME_KEY_N64_PREFIX:
		return N64Identity::statePrefix(game->getPath());
	case ES_STATE_GAME_KEY_N64_NAME:
		return N64Identity::stateName(game->getPath());
	case ES_STATE_GAME_KEY_3DS:
		return GameIdentity::n3dsProgramId(game->getPath());
	default:
		return nofileextension ? Utils::FileSystem::getStem(game->getPath()) : Utils::FileSystem::getFileName(game->getPath());
	}
}
