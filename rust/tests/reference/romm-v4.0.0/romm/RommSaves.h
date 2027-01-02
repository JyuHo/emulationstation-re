#pragma once
#ifndef ES_APP_ROMM_ROMM_SAVES_H
#define ES_APP_ROMM_ROMM_SAVES_H

#include "romm/RommSaveLayout.h"

#include <atomic>
#include <ctime>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class FileData;

namespace Romm
{
	struct SaveJob
	{
		std::string path;   // game path, ledger key
		std::string name;
		std::string system;
		int romId = 0;
		SaveLayout layout;
		LocalSaveUnit unit;
	};

	struct SaveConflict
	{
		std::string gamePath;
		std::string gameName;
		std::string localDate;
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

	// Save files and save states through the RomM 5.4 device-sync protocol:
	// POST /api/sync/negotiate, then /api/saves upload/download and session completion.
	class RommSaves
	{
	  public:
		static bool isEnabled();

		// UI thread: the game is a local RomM game with a known save layout.
		static bool prepare(FileData* game, SaveJob& job);

		// Worker threads.
		static SaveCheck beforeLaunch(FileData* game, SaveConflict& conflict, std::string& message);
		static bool resolve(FileData* game, bool useServer, std::string& message);
		static bool syncAll(std::string& message);

		// UI thread: starts a background sync when one is not already running.
		static void afterGameAsync(FileData* game);
		static void syncAllAsync();
		static void stop();

		static std::string getStatus();
		static size_t pendingConflicts();

		// The launch right after a sync does not sync again.
		static void markChecked(const std::string& path);
		static bool consumeChecked(const std::string& path);

	  private:
		enum class ConflictPolicy
		{
			Skip,
			KeepLocal,
			UseServer
		};

		static bool syncJobs(const std::vector<SaveJob>& jobs, ConflictPolicy policy, SaveConflict& conflict, std::string& message);
		static void startWorker(const std::function<void()>& work);
	};
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_SAVES_H
