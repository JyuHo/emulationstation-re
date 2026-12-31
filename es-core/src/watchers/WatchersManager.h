#pragma once

#include <thread>
#include <condition_variable>
#include <mutex>
#include <vector>
#include <cstdint>

class WatchersManager;

class IWatcher
{
	friend class WatchersManager;

protected:
	virtual bool enabled() = 0;
	virtual int  updateTime() = 0;
	virtual bool check() = 0;

	virtual int  initialUpdateTime() { return 5 * 1000; } // 15 seconds
};

class IWatcherNotify
{
public:
	virtual void OnWatcherChanged(IWatcher* component) = 0;
};

class WatchersManager
{
public:
	template <typename T>
	static T* GetComponent()
	{
		std::vector<IWatcher*> components;
		getComponents(components);

		for (IWatcher* component : components)
		{
			T* sgview = dynamic_cast<T*>(component);
			if (sgview != nullptr)
				return sgview;
		}

		return nullptr;
	}

	static void RegisterComponent(IWatcher* instance);

	static void RegisterNotify(IWatcherNotify* instance);
	static void UnregisterNotify(IWatcherNotify* instance);

	static void ResetComponent(IWatcher* instance);

	static WatchersManager* getInstance();
	static void             stop();
	static void             pause();
	static void             resume();

	virtual ~WatchersManager();

private:
	WatchersManager();

	static WatchersManager* mInstance;

	static void getComponents(std::vector<IWatcher*>& components);
	void NotifyComponentChanged(IWatcher* component);

	static bool rustIsRunning(void* context);
	static bool rustEnabled(void* context, void* component);
	static int32_t rustUpdateTime(void* context, void* component);
	static bool rustCheck(void* context, void* component);
	static void rustChanged(void* context, void* component);

	static std::mutex mWatchersLock;

	static std::mutex mNotificationLock;

	std::mutex										mThreadLock;
	std::condition_variable mEvent;

	std::thread*									mThread;

	void run();
};
