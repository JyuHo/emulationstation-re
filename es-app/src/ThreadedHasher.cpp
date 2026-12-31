#include "ThreadedHasher.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "Window.h"
#include "FileData.h"
#include "components/AsyncNotificationComponent.h"
#include "guis/GuiMsgBox.h"
#include "Gamelist.h"
#include "RetroAchievements.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "FileData.h"
#include "ApiSystem.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include <unordered_set>
#include <queue>
#include <utility>

#include "LocaleES.h"

#define ICONINDEX _U("\uF002 ")

ThreadedHasher* ThreadedHasher::mInstance = nullptr;
bool ThreadedHasher::mPaused = false;

static std::mutex mLoaderLock;

ThreadedHasher::ThreadedHasher(Window* window, HasherType type, std::queue<FileData*> searchQueue, bool forceAllGames)
	: mWindow(window)
{
	mForce = forceAllGames;
	mExit = false;
	mType = type;

	mSearchQueue = std::move(searchQueue);
	mTotal = mSearchQueue.size();

	if ((mType & HASH_CHEEVOS_MD5) == HASH_CHEEVOS_MD5)
	{
		try
		{
			mCheevosHashes = RetroAchievements::getCheevosHashes();
			if (mCheevosHashes.size() == 0)
				while (!mSearchQueue.empty())
					mSearchQueue.pop();
		}
		catch (const std::exception& e)
		{
			mType = (HasherType)0;
			throw e;
		}
	}

	mWndNotification = mWindow->createAsyncNotificationComponent();

	if (mType == HASH_CHEEVOS_MD5)
		mWndNotification->updateTitle(ICONINDEX + _("SEARCHING RETROACHIEVEMENTS"));
	else 
		mWndNotification->updateTitle(ICONINDEX + _("SEARCHING NETPLAY GAMES"));

	int num_threads = static_cast<int>(es_hasher_thread_count(std::thread::hardware_concurrency()));

	mThreadCount = num_threads;
	for (int i = 0; i < num_threads; i++)
		mThreads.push_back(new std::thread(&ThreadedHasher::run, this));
}

ThreadedHasher::~ThreadedHasher()
{
	if ((mType & HASH_CHEEVOS_MD5) == HASH_CHEEVOS_MD5)
		mWindow->displayNotificationMessage(ICONINDEX + _("INDEXING COMPLETED") + std::string(". ") + _("UPDATE GAMELISTS TO APPLY CHANGES."));

	mWndNotification->close();
	mWndNotification = nullptr;

	ThreadedHasher::mInstance = nullptr;
}

std::string ThreadedHasher::formatGameName(FileData* game)
{
	std::string name;
	es_hasher_format_name(Utils::RustText::view(game->getSystemName()), Utils::RustText::view(game->getName()), &name, Utils::RustText::append);
	return name;
}

void ThreadedHasher::updateUI(const std::string& label)
{
	const int percent = es_hasher_progress(mSearchQueue.size(), mTotal);

	mWndNotification->updateText(label);
	mWndNotification->updatePercent(percent);	
}

void ThreadedHasher::run()
{
	std::unique_lock<std::mutex> lock(mLoaderLock);

	bool cheevos = ((mType & HASH_CHEEVOS_MD5) == HASH_CHEEVOS_MD5);
	bool netplay = ((mType & HASH_NETPLAY_CRC) == HASH_NETPLAY_CRC);

	while (!mExit && !mSearchQueue.empty())
	{
		FileData* game = mSearchQueue.front();

		auto label = formatGameName(game);

		LOG(LogDebug) << "Hashing " << formatGameName(game);
		updateUI(label);

		mSearchQueue.pop();

		lock.unlock();

		if (mPaused)
		{
			while (!mExit && mPaused)
			{
				std::this_thread::yield();
				std::this_thread::sleep_for(std::chrono::milliseconds(500));
			}
		}		

		if (netplay)
		{
			LOG(LogDebug) << "CheckCrc32 : " << label;
			game->checkCrc32(mForce);
		}

		if (cheevos)
		{
			LOG(LogDebug) << "CheckCheevosHash : " << label;
			game->checkCheevosHash(mForce);

			std::string hash;
			es_hasher_uppercase_hash(Utils::RustText::view(game->getMetadata(MetaDataId::CheevosHash)), &hash, Utils::RustText::append);
			if (!hash.empty())
			{
				auto cheevos = mCheevosHashes.find(hash);
				if (cheevos != mCheevosHashes.cend())
					game->setMetadata(MetaDataId::CheevosId, cheevos->second);
				else
					game->setMetadata(MetaDataId::CheevosId, "");
			}

			LOG(LogDebug) << "CheckCheevosHash OK : " << label;;
		}		

		lock.lock();
	}

	mThreadCount--;

	if (mThreadCount == 0)
	{
		lock.unlock();
		delete this;
		ThreadedHasher::mInstance = nullptr;

	}
}

bool ThreadedHasher::checkCloseIfRunning(Window* window)
{
	if (ThreadedHasher::mInstance != nullptr)
	{
		window->pushGui(new GuiMsgBox(window, _("GAME HASHING IS RUNNING. DO YOU WANT TO STOP IT?"), _("YES"), []
		{
			ThreadedHasher::stop();
		}, _("NO"), nullptr));

		return false;
	}

	return true;
}

void ThreadedHasher::start(Window* window, HasherType type, bool forceAllGames, bool silent, std::set<std::string>* systems)
{
	if (ThreadedHasher::mInstance != nullptr)
	{
		if (silent)
			return;

		if (!checkCloseIfRunning(window))
			return;
	}
	
	std::queue<FileData*> searchQueue;
	
	for (auto sys : SystemData::sSystemVector)
	{
		const bool isGroup = sys->isGroupSystem();
		const bool isCollection = sys->isCollection();
		const bool netplaySupported = !isGroup && !isCollection && sys->isNetplaySupported();
		const bool cheevosSupported = !isGroup && !isCollection && sys->isCheevosSupported();
		const bool passesFilter = systems == nullptr || systems->find(sys->getName()) != systems->cend();

		if (!es_hasher_system_selected(type, netplaySupported, cheevosSupported, passesFilter, isGroup, isCollection, sys->isGameSystem(),
		        sys->getRootFolder() != nullptr, sys->isGroupChildSystem(), sys->isHidden(), sys->isVisible()))
			continue;

		for (auto file : sys->getRootFolder()->getFilesRecursive(GAME))
		{
			const std::string crc32 = file->getMetadata(MetaDataId::Crc32);
			const std::string cheevosHash = file->getMetadata(MetaDataId::CheevosHash);
			const uint32_t work = es_hasher_game_work(type, forceAllGames, file->isRemote(), Utils::RustText::view(crc32),
			    Utils::RustText::view(cheevosHash), Utils::RustText::view(file->getPath()));
			if (work != 0)
				searchQueue.push(file);
		}
	}

	if (searchQueue.size() == 0)
	{
		if (!silent)
			window->pushGui(new GuiMsgBox(window, _("NO GAMES FIT THAT CRITERIA.")));

		return;
	}

	try
	{
		ThreadedHasher::mInstance = new ThreadedHasher(window, type, searchQueue, forceAllGames);
	}
	catch (const std::exception& e)
	{
		LOG(LogError) << "Game Hash failed : " << e.what();

		if (!silent)
			window->pushGui(new GuiMsgBox(window, e.what()));
	}	
}

void ThreadedHasher::stop()
{
	auto thread = ThreadedHasher::mInstance;
	if (thread == nullptr)
		return;

	try
	{
		thread->mExit = true;
	}
	catch (...) {}
}

