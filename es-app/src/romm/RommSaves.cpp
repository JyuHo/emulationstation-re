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
#include "es_rust_romm_save_local.h"
#include "utils/RustText.h"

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
			return Utils::RustText::text(es_romm_save_emulator_of(Utils::RustText::view(job.layout.emulator), Utils::RustText::view(job.layout.bankCore)));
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
		return es_romm_save_sync_enabled(config.syncSaves, config.isUsable());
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
		const bool isGame = game != nullptr && game->getType() == GAME;
		FileData* source = isGame ? game->getSourceFileData() : nullptr;
		const bool hasSource = source != nullptr;
		const bool isRemote = hasSource && source->isRemote();
		const int romId = hasSource && !isRemote ? RommCatalog::getRomId(source->getPath()) : 0;
		if (!es_romm_save_can_prepare_source(isGame, hasSource, isRemote, romId))
			return false;

		SaveLayout layout = RommSaveLayout::forGame(source);
		if (!es_romm_save_layout_valid(layout.hasSave(), layout.hasStates()))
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
