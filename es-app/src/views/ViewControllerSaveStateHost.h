#pragma once
#ifndef ES_APP_VIEWS_VIEW_CONTROLLER_SAVE_STATE_HOST_H
#define ES_APP_VIEWS_VIEW_CONTROLLER_SAVE_STATE_HOST_H

// What the saved states ask when a game starts, for view_navigation.rs.

#include "FileData.h"
#include "SaveStateRepository.h"
#include "SystemData.h"
#include "es_rust_ui_views.h"
#include "utils/RustText.h"

namespace ViewSaveStateHost
{
	struct SaveStateContext
	{
		FileData* game;
	};

	inline bool saveStateEnabled(void* context) noexcept
	{
		return SaveStateRepository::isEnabled(static_cast<SaveStateContext*>(context)->game);
	}

	inline void saveStateMode(void* context, void* out, EsAppend append) noexcept
	{
		const std::string mode = static_cast<SaveStateContext*>(context)->game->getCurrentGameSetting("savestates");
		const EsText text = Utils::RustText::view(mode);
		append(out, text.data, text.length);
	}

	inline bool saveStateHasSaves(void* context) noexcept
	{
		FileData* game = static_cast<SaveStateContext*>(context)->game;
		return game->getSourceFileData()->getSystem()->getSaveStateRepository()->hasSaveStates(game);
	}

	inline EsSaveStateHost host(SaveStateContext& context) noexcept
	{
		return { &context, saveStateEnabled, saveStateMode, saveStateHasSaves };
	}
}   // namespace ViewSaveStateHost

#endif   // ES_APP_VIEWS_VIEW_CONTROLLER_SAVE_STATE_HOST_H
