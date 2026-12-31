#include "WatchersManager.h"
#include "Log.h"
#include "es_rust_core_socle.h"
#include <chrono>

std::mutex WatchersManager::mNotificationLock;
std::mutex WatchersManager::mWatchersLock;

WatchersManager* WatchersManager::mInstance = nullptr;

namespace
{
	// The lists outlive the manager, as the static ones did; the notifications are kept when it stops.
	EsCoreWatchers* watchersState()
	{
		static EsCoreWatchers* state = es_core_watchers_new();
		return state;
	}

	int64_t nowNs()
	{
		return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}
}   // namespace

WatchersManager* WatchersManager::getInstance()
{
	if (mInstance == nullptr)
		mInstance = new WatchersManager();

	return mInstance;
}

void WatchersManager::stop()
{
	if (mInstance != nullptr)
	{
		delete mInstance;
		mInstance = nullptr;
	}
}

void WatchersManager::pause()
{
	if (mInstance == nullptr)
		return;

	{
		std::unique_lock<std::mutex> lock(mInstance->mThreadLock);
		es_core_watchers_set_paused(watchersState(), true);
	}

	mInstance->mEvent.notify_all();
}

void WatchersManager::resume()
{
	if (mInstance == nullptr)
		return;

	{
		std::unique_lock<std::mutex> lock(mInstance->mThreadLock);
		es_core_watchers_set_paused(watchersState(), false);
	}

	mInstance->mEvent.notify_all();
}

WatchersManager::WatchersManager()
{
	LOG(LogDebug) << "WatchersManager : Starting";

	es_core_watchers_set_running(watchersState(), true);
	es_core_watchers_set_paused(watchersState(), false);
	mThread = new std::thread(&WatchersManager::run, this);
}

void WatchersManager::RegisterComponent(IWatcher* instance)
{
	std::unique_lock<std::mutex> lock(mWatchersLock);
	es_core_watchers_register(watchersState(), instance, nowNs(), instance->initialUpdateTime());
}

void WatchersManager::ResetComponent(IWatcher* instance)
{
	std::unique_lock<std::mutex> lock(mWatchersLock);
	es_core_watchers_reset(watchersState(), instance, nowNs());
}

void WatchersManager::RegisterNotify(IWatcherNotify* instance)
{
	std::unique_lock<std::mutex> lock(mNotificationLock);
	es_core_watchers_add_notification(watchersState(), instance);
}

void WatchersManager::UnregisterNotify(IWatcherNotify* instance)
{
	std::unique_lock<std::mutex> lock(mNotificationLock);
	es_core_watchers_remove_notification(watchersState(), instance);
}

void WatchersManager::getComponents(std::vector<IWatcher*>& components)
{
	components.clear();

	std::unique_lock<std::mutex> lock(mWatchersLock);
	const size_t count = es_core_watchers_component_count(watchersState());
	components.reserve(count);
	for (size_t index = 0; index < count; ++index)
		components.push_back(static_cast<IWatcher*>(es_core_watchers_component_at(watchersState(), index)));
}

void WatchersManager::NotifyComponentChanged(IWatcher* component)
{
	std::unique_lock<std::mutex> lock(mNotificationLock);

	const size_t count = es_core_watchers_notification_count(watchersState());
	for (size_t index = 0; index < count; ++index)
	{
		IWatcherNotify* listener = static_cast<IWatcherNotify*>(es_core_watchers_notification_at(watchersState(), index));
		listener->OnWatcherChanged(component);
	}
}

WatchersManager::~WatchersManager()
{
	if (mThread == nullptr)
		return;

	LOG(LogDebug) << "WatchersManager : Exit";

	{
		std::unique_lock<std::mutex> lock(mThreadLock);
		es_core_watchers_set_running(watchersState(), false);
	}
	mEvent.notify_all();

	mThread->join();
	delete mThread;
	mThread = nullptr;

	// Remove locks after the thread has stopped
	{
		std::unique_lock<std::mutex> lock(mWatchersLock);
		es_core_watchers_clear_components(watchersState());
	}
}

bool WatchersManager::rustIsRunning(void* /*context*/)
{
	return es_core_watchers_is_running(watchersState());
}

bool WatchersManager::rustEnabled(void* /*context*/, void* component)
{
	return static_cast<IWatcher*>(component)->enabled();
}

int32_t WatchersManager::rustUpdateTime(void* /*context*/, void* component)
{
	return static_cast<IWatcher*>(component)->updateTime();
}

bool WatchersManager::rustCheck(void* /*context*/, void* component)
{
	return static_cast<IWatcher*>(component)->check();
}

void WatchersManager::rustChanged(void* context, void* component)
{
	static_cast<WatchersManager*>(context)->NotifyComponentChanged(static_cast<IWatcher*>(component));
}

void WatchersManager::run()
{
	while (es_core_watchers_is_running(watchersState()))
	{
		// ThreadLock
		{
			std::unique_lock<std::mutex> lock(mThreadLock);

			if (es_core_watchers_is_paused(watchersState()))
				mEvent.wait(lock, [this]()
				    { return !es_core_watchers_is_paused(watchersState()) || !es_core_watchers_is_running(watchersState()); });
			else
				mEvent.wait_for(lock, std::chrono::seconds(1));

			if (!es_core_watchers_is_running(watchersState()))
				return;

			if (es_core_watchers_is_paused(watchersState()))
				continue;
		}

		// Notification Lock
		{
			std::unique_lock<std::mutex> lock(mWatchersLock);

			const EsCoreWatchersHost host = { this, rustIsRunning, rustEnabled, rustUpdateTime, rustCheck, rustChanged };
			es_core_watchers_run_round(watchersState(), &host, nowNs());
		}
	}
}
