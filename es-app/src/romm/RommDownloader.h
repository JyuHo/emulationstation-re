#pragma once
#ifndef ES_APP_ROMM_ROMM_DOWNLOADER_H
#define ES_APP_ROMM_ROMM_DOWNLOADER_H

#include <atomic>
#include <functional>
#include <string>

class FileData;

namespace Romm
{
	// Worker thread: downloads the remote game whose ES path is 'path' to that exact path.
	bool downloadGame(const std::string& path, const std::function<void(int percent, long long bytes)>& progress,
	    const std::atomic<bool>* cancel, std::string& error);

	// UI thread, after a successful download: the entry becomes a local game (media next to the rom,
	// metadata saved to the gamelist). refreshViews = false for batches (one reload at the end).
	void onGameDownloaded(FileData* game, bool refreshViews = true);

	// Before ES deletes a game's files: the ones that it does not find go too
	void onGameDeleting(FileData* game);

	// A RomM game deleted from the device becomes a cloud game again (true). False: not a RomM game.
	bool onGameDeleted(FileData* game);
}   // namespace Romm

#endif
