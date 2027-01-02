#pragma once
#ifndef ES_APP_ROMM_ROMM_SAVES_H
#define ES_APP_ROMM_ROMM_SAVES_H

#include <string>

class FileData;

namespace Romm
{
	// The saves that changed on both sides
	struct SaveConflict
	{
		std::string gamePath;
		std::string gameName;
		std::string localDate;   // of the first one, or nothing if this device has no save
		std::string remoteDate;
		int count = 0;

		bool empty() const
		{
			return count == 0;
		}
	};

	enum class SaveCheck
	{
		Ready,
		Conflict,
		Failed
	};

	// The saves and the saved states of the games that are on the server too. Rust synchronizes them:
	// es-utils/src/romm_save_sync.rs
	class RommSaves
	{
	  public:
		static bool isEnabled();

		// These wait for the end: for worker threads. The message is for the player
		static SaveCheck beforeLaunch(FileData* game, SaveConflict& conflict, std::string& message);
		static bool resolve(FileData* game, bool useServer, std::string& message);
		static bool syncAll(std::string& message);

		// In another thread, when none is already running
		static void afterGameAsync(FileData* game);
		static void syncAllAsync();
		static void stop();

		static std::string getStatus();

		// The launch right after a synchronization does not do it again
		static void markChecked(const std::string& path);
		static bool consumeChecked(const std::string& path);
	};
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_SAVES_H
