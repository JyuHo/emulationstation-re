// What is true of the game: Rust tells the entries of its menu from it (rust/es-utils/src/option_menus/game.rs).
#include "guis/GuiGameOptions.h"

#include "ApiSystem.h"
#include "CollectionSystemManager.h"
#include "PlatformId.h"
#include "SaveStateRepository.h"
#include "SystemData.h"
#include "ZaparooSupport.h"
#include "es_rust_option_menus.h"
#include "utils/FileSystemUtil.h"
#include "views/UIModeController.h"

namespace
{
	// The fact, if it is true
	uint32_t fact(uint32_t name, bool isTrue)
	{
		return isTrue ? name : 0;
	}

	bool hasScript(ApiSystem::ScriptId script)
	{
		return ApiSystem::getInstance()->isScriptingSupported(script);
	}

	uint32_t mediaFacts(FileData* game)
	{
		const auto hasFile = [game](MetaDataId id)
		{ return Utils::FileSystem::exists(game->getMetadata(id)); };
		const bool hasDocuments = hasScript(ApiSystem::ScriptId::PDFEXTRACTION);

		return fact(ES_GAME_MANUAL, hasDocuments && hasFile(MetaDataId::Manual)) |
		    fact(ES_GAME_MAGAZINE, hasDocuments && hasFile(MetaDataId::Magazine)) |
		    fact(ES_GAME_MAP, hasFile(MetaDataId::Map)) |
		    fact(ES_GAME_VIDEO, hasFile(MetaDataId::Video)) |
		    fact(ES_GAME_MEDIAS, !game->getSourceFileData()->getFileMedias().empty()) |
		    fact(ES_GAME_ACHIEVEMENTS, game->hasCheevos());
	}

	// How it can be launched, and what its emulator has
	uint32_t playFacts(FileData* game)
	{
		const auto source = game->getSourceFileData()->getSystem();
		const bool hasZaparoo = Zaparoo::isZaparooEnabled();
		const bool hasOptions = source->hasFeatures() || source->hasEmulatorSelection();

		uint32_t facts = fact(ES_GAME_ZAPAROO, hasZaparoo) |
		    fact(ES_GAME_NFC, !hasZaparoo && hasScript(ApiSystem::ScriptId::NFC) && ApiSystem::getInstance()->nfc_is_available()) |
		    fact(ES_GAME_KEYS, game->hasKeyboardMapping()) |
		    fact(ES_GAME_ADVANCED, hasOptions && hasScript(ApiSystem::GAMESETTINGS)) |
		    fact(ES_GAME_CAN_MAP, game->isFeatureSupported(EmulatorFeatures::Features::padTokeyboard));
		if (game->getType() == GAME)
			facts |= fact(ES_GAME_SAVES, SaveStateRepository::isEnabled(game)) |
			    fact(ES_GAME_NETPLAY, game->isNetplaySupported()) |
			    fact(ES_GAME_REMOTE, game->isRemote());
		return facts;
	}
}   // namespace

uint32_t GuiGameOptions::facts() const
{
	const bool isGame = mGame->getType() == GAME;
	const bool isFolder = mGame->getType() == FOLDER;
	const bool isInCollection = mSystem->isCollection();
	const bool isStorage = isFolder && static_cast<FolderData*>(mGame)->isVirtualStorage();

	return mediaFacts(mGame) | playFacts(mGame) |
	    fact(ES_GAME_GAME, isGame) |
	    fact(ES_GAME_FOLDER, isFolder) |
	    fact(ES_GAME_IMAGES, mGame->getSourceFileData()->getSystem()->hasPlatformId(PlatformIds::IMAGEVIEWER)) |
	    fact(ES_GAME_PLACEHOLDER, mGame->isPlaceHolder() || isStorage || (isFolder && isInCollection)) |
	    fact(ES_GAME_COLLECTION, isFolder && isInCollection && CollectionSystemManager::get()->isCustomCollection(mSystem->getName())) |
	    fact(ES_GAME_CAN_COLLECT, isGame && (mSystem->isGameSystem() || mSystem->isGroupSystem())) |
	    fact(ES_GAME_FULL, UIModeController::getInstance()->isUIModeFull()) |
	    fact(ES_GAME_ALL_GAMES, SystemData::getSystem("all") != nullptr);
}
