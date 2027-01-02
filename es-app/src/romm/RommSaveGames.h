#pragma once
#ifndef ES_APP_ROMM_ROMM_SAVE_GAMES_H
#define ES_APP_ROMM_ROMM_SAVE_GAMES_H

#include "es_rust_romm_saves.h"

#include <functional>

class FileData;

// What the synchronization of the saves needs to know of the games and of their emulators
namespace Romm
{
	// Calls use if the game is on this device and on the server too. The texts are only valid during the call
	void withSaveGame(FileData* game, const std::function<void(const EsRommSaveGame&)>& use);

	// For Romm::host()
	void savesFolder(void* out, EsAppend append) noexcept;
	void gamesWithSaves(void* out, void (*give)(void* out, const EsRommSaveGame* game)) noexcept;
	void refreshSaveStates() noexcept;
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_SAVE_GAMES_H
