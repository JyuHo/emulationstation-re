#pragma once
#ifndef ES_APP_VIEWS_GAME_LIST_GAME_FACTS_HOST_H
#define ES_APP_VIEWS_GAME_LIST_GAME_FACTS_HOST_H

// What the facts of a game ask of its files, for game_details.rs.

#include "FileData.h"
#include "MetaData.h"
#include "SaveStateRepository.h"
#include "Settings.h"
#include "SystemData.h"
#include "es_rust_ui_views.h"
#include "utils/FileSystemUtil.h"

namespace GameFactsHost
{
	struct MediaContext
	{
		FileData* game;
		std::string path;
	};

	inline bool mediaPreloaded(void*) noexcept
	{
		return Settings::getInstance()->getBool("PreloadMedias");
	}

	inline bool mediaPathNonEmpty(void* context) noexcept
	{
		return !static_cast<MediaContext*>(context)->path.empty();
	}

	inline bool mediaExists(void* context) noexcept
	{
		return Utils::FileSystem::exists(static_cast<MediaContext*>(context)->path);
	}

	inline bool hasMedia(FileData* game, MetaDataId id)
	{
		MediaContext context = { game, game->getMetadata(id) };
		const EsGameMediaHost host = { &context, mediaPreloaded, mediaPathNonEmpty, mediaExists };
		return es_game_media_exists(&host);
	}

	struct SaveStateContext
	{
		FileData* game;
	};

	inline bool saveStatesEnabled(void* context) noexcept
	{
		return SaveStateRepository::isEnabled(static_cast<SaveStateContext*>(context)->game);
	}

	inline bool saveStatesHave(void* context) noexcept
	{
		FileData* game = static_cast<SaveStateContext*>(context)->game;
		return game->getSourceFileData()->getSystem()->getSaveStateRepository()->hasSaveStates(game);
	}

	inline EsGameAnswer saveStatesAnswer(FileData* game)
	{
		SaveStateContext context = { game };
		const EsGameSaveStateHost host = { &context, saveStatesEnabled, saveStatesHave };
		return es_game_save_state_fact(&host);
	}
}   // namespace GameFactsHost

#endif   // ES_APP_VIEWS_GAME_LIST_GAME_FACTS_HOST_H
