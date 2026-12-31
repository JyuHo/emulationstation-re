#pragma once
#ifndef ES_APP_VIEWS_GAME_LIST_GAME_NAME_FORMATTER_HOST_H
#define ES_APP_VIEWS_GAME_LIST_GAME_NAME_FORMATTER_HOST_H

// What the names of the lists ask of a system, for game_name.rs.

#include "Settings.h"
#include "SystemData.h"
#include "es_rust_ui_views.h"
#include "utils/RustText.h"

namespace GameNameHost
{
	struct SystemNameContext
	{
		SystemData* system;
	};

	inline bool systemNameIsGame(void* context) noexcept
	{
		return static_cast<SystemNameContext*>(context)->system->isGameSystem();
	}

	inline bool systemNameIsCollection(void* context) noexcept
	{
		return static_cast<SystemNameContext*>(context)->system->isCollection();
	}

	inline bool systemNameCollectionShowInfo(void*) noexcept
	{
		return Settings::getInstance()->getBool("CollectionShowSystemInfo");
	}

	inline void systemNameFolderViewMode(void* context, void* out, EsAppend append) noexcept
	{
		const std::string mode = static_cast<SystemNameContext*>(context)->system->getFolderViewMode();
		const EsText text = Utils::RustText::view(mode);
		append(out, text.data, text.length);
	}

	inline EsSystemNameHost systemNameHost(SystemNameContext& context) noexcept
	{
		return { &context, systemNameIsGame, systemNameIsCollection, systemNameCollectionShowInfo, systemNameFolderViewMode };
	}
}   // namespace GameNameHost

#endif   // ES_APP_VIEWS_GAME_LIST_GAME_NAME_FORMATTER_HOST_H
