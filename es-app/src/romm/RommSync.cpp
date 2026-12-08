#include "romm/RommSync.h"

#include "romm/RommConfig.h"
#include "romm/RommSaves.h"
#include "romm/RommSyncInternal.h"
#include "romm/RommWork.h"

#include "LocaleES.h"
#include "Log.h"
#include "Window.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace Romm
{
	Window* RommSync::sWindow = nullptr;
	std::thread RommSync::sThread;
	std::mutex RommSync::sMutex;
	std::string RommSync::sStatus;
	std::atomic<bool> RommSync::sRunning(false);
	std::atomic<bool> RommSync::sCancel(false);
	std::atomic<bool> RommSync::sPendingChanges(false);

	void RommSync::setStatus(const std::string& status)
	{
		std::unique_lock<std::mutex> lock(sMutex);
		sStatus = status;
	}

	std::string RommSync::getStatus()
	{
		std::unique_lock<std::mutex> lock(sMutex);
		return sStatus;
	}

	void RommSync::notify(const std::string& message)
	{
		Window* window = sWindow;
		if (window == nullptr)
			return;

		window->postToUiThread([window, message]
		    { window->displayNotificationMessage(message); });
	}

	void RommSync::start(Window* window)
	{
		sWindow = window;

		if (RommConfig::load().isUsable())
			requestSync(false);
		else
			setStatus(_("NOT CONFIGURED"));
	}

	void RommSync::stop()
	{
		sCancel = true;

		if (sThread.joinable())
			sThread.join();

		sWindow = nullptr;
	}

	void RommSync::cancel()
	{
		sCancel = true;
	}

	bool RommSync::requestSync(bool full)
	{
		bool expected = false;
		if (!sRunning.compare_exchange_strong(expected, true))
			return false;

		// A previous run has finished (sRunning was false): reap its thread before replacing it.
		if (sThread.joinable())
			sThread.join();

		sCancel = false;
		setStatus(_("SYNCHRONIZING..."));
		sThread = std::thread(&RommSync::run, full);
		return true;
	}

	void RommSync::run(bool full)
	{
		struct RunningGuard
		{
			std::atomic<bool>& flag;
			~RunningGuard()
			{
				flag = false;
			}
		} runningGuard{ sRunning };

		(void)full;

		lowerThreadPriority();

		RommConfig config = RommConfig::load();
		if (!config.isUsable())
		{
			setStatus(_("NOT CONFIGURED"));
			return;
		}

		// What the stages share. Each one only does its own phase; run() decides what comes next.
		SyncContext ctx(config);

		// Platforms first: they give the mapping every record and firmware file needs.
		if (!syncPlatforms(ctx))
			return;

		// Previous snapshot, then the new one. A failure in either stops before anything is published.
		loadSnapshot(ctx);

		if (!fetchLibrary(ctx) || !writeSnapshots(ctx))
			return;

		// The library is on disk: collections, firmware and the state can follow. None of them stops
		// the run, and none of them changes the game lists.
		syncCollections(ctx);
		syncFirmware(ctx);
		writeStateAndNotify(ctx);
		syncMedia(ctx);

		// Save files and states of the installed games, in the background. The save sync has its
		// own cancellation flag, so it only starts when this run was not cancelled.
		if (!sCancel && ctx.config.syncSaves)
			RommSaves::syncAllAsync();

		// Once every step that can be cancelled has run: report the library the snapshots now hold.
		setStatus(std::to_string(ctx.records.size()) + " " + _("GAMES"));

		LOG(LogInfo) << "RomM: library synchronized: " << ctx.records.size() << " games, "
		             << ctx.added << " added, " << ctx.removed << " removed";
	}
}   // namespace Romm
