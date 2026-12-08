// Save synchronization of RomM: the cancellation flag, the status line and the worker thread that
// runs a synchronization in the background. The slot preparation, the transfers and the negotiation
// live in their own files; this one owns the lifecycle and the small queries of the UI.
#include "romm/RommSaves.h"
#include "romm/RommSavesInternal.h"

#include "FileData.h"
#include "romm/RommCatalog.h"
#include "romm/RommConfig.h"
#include "romm/RommSaveLayout.h"
#include "romm/RommSync.h"

#include "Log.h"
#include "SystemData.h"
#include "Window.h"

#include <atomic>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace Romm
{
	namespace SaveDetail
	{
		std::atomic<bool> cancel(false);
		std::atomic<bool> sRunning(false);
		std::atomic<size_t> pendingConflicts(0);
		std::mutex sStatusMutex;
		std::string sStatus;
		std::mutex sThreadMutex;
		std::mutex syncMutex;
		std::thread sThread;
		std::mutex sCheckedMutex;
		std::set<std::string> sChecked;

		void setStatus(const std::string& status)
		{
			std::unique_lock<std::mutex> lock(sStatusMutex);
			sStatus = status;
		}

		std::string emulatorOf(const SaveJob& job)
		{
			return job.layout.bankCore.empty() ? job.layout.emulator : job.layout.bankCore;
		}
	}   // namespace SaveDetail

	using namespace SaveDetail;

	void RommSaves::startWorker(const std::function<void()>& work)
	{
		std::unique_lock<std::mutex> lock(sThreadMutex);
		if (sRunning)
			return;

		if (sThread.joinable())
			sThread.join();

		cancel = false;
		sRunning = true;
		sThread = std::thread([work]
		    {
			work();
			sRunning = false; });
	}

	void RommSaves::afterGameAsync(FileData* game)
	{
		if (!isEnabled())
			return;

		SaveJob job;
		if (!prepare(game, job))
			return;

		startWorker([job]
		    {
			SaveConflict conflict;
			std::string message;
			syncJobs({ job }, ConflictPolicy::Skip, conflict, message); });
	}

	void RommSaves::syncAllAsync()
	{
		if (!isEnabled())
			return;

		startWorker([]
		    {
			std::string message;
			syncAll(message); });
	}

	void RommSaves::stop()
	{
		cancel = true;

		std::thread worker;
		{
			std::unique_lock<std::mutex> lock(sThreadMutex);
			worker = std::move(sThread);
		}

		if (worker.joinable())
			worker.join();

		sRunning = false;
		cancel = false;
	}

	bool RommSaves::isEnabled()
	{
		RommConfig config = RommConfig::load();
		return config.syncSaves && config.isUsable();
	}

	std::string RommSaves::getStatus()
	{
		std::unique_lock<std::mutex> lock(sStatusMutex);
		return sStatus;
	}

	size_t RommSaves::pendingConflicts()
	{
		return SaveDetail::pendingConflicts;
	}

	void RommSaves::markChecked(const std::string& path)
	{
		std::unique_lock<std::mutex> lock(sCheckedMutex);
		sChecked.insert(path);
	}

	bool RommSaves::consumeChecked(const std::string& path)
	{
		std::unique_lock<std::mutex> lock(sCheckedMutex);
		return sChecked.erase(path) > 0;
	}
	bool RommSaves::prepare(FileData* game, SaveJob& job)
	{
		if (game == nullptr || game->getType() != GAME)
			return false;

		FileData* source = game->getSourceFileData();
		if (source == nullptr || source->isRemote())
			return false;

		int romId = RommCatalog::getRomId(source->getPath());
		if (romId <= 0)
			return false;

		SaveLayout layout = RommSaveLayout::forGame(source);
		if (!layout.valid)
			return false;

		job.path = source->getPath();
		job.name = source->getName();
		job.system = source->getSystem() != nullptr ? source->getSystem()->getName() : std::string();
		job.romId = romId;
		job.layout = layout;
		job.unit = RommSaveLayout::readLocal(layout);
		return true;
	}

}   // namespace Romm
