#ifndef __THREADPOOL
#define __THREADPOOL

// Work queue shared by the asynchronous jobs of the frontend. A pool owns a
// fixed set of worker threads (two per core by default) running the work items
// queued from the UI thread, so long operations such as scraping or file
// scanning do not block rendering. queueWorkItem() returns a shared WorkItem
// that the caller can poll or wait for; the wait helpers cover one item, a list
// of items, or every item except the one already running. The pool starts on
// the first wait or explicitly, and its destructor stops the workers.

#include <thread>
#include <mutex>
#include <queue>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>
#include <initializer_list>
#include <string>

namespace Utils
{
	class WorkItem
	{
	public:
		WorkItem() : mDone(false) {}

		bool isDone() const { return mDone.load(); }
		void wait() const;

	private:
		friend class ThreadPool;
		std::atomic<bool> mDone;
	};

	using WorkItemPtr = std::shared_ptr<WorkItem>;

	class ThreadPool
	{
	public:
		typedef std::function<void(void)> work_function;

		ThreadPool(const std::string& poolName = "", int threadByCore = 2);
		~ThreadPool();

		void start();
		WorkItemPtr queueWorkItem(work_function work);

		void wait();
		void wait(const work_function& work, int delay = 50);

		void waitAll(std::initializer_list<WorkItemPtr> items);

		void waitAllExcept(WorkItemPtr excluded);
		void waitAllExcept(std::initializer_list<WorkItemPtr> excluded);

		void cancel() { mRunning = false; }
		void stop();

		bool isRunning()
		{
			return mRunning.load();
		}

	private:
	  std::atomic<bool> mRunning;
	  std::atomic<bool> mWaiting;

	  struct WorkEntry
	  {
		  work_function fn;
		  WorkItemPtr item;
	  };

		std::queue<WorkEntry> mWorkQueue;
		std::atomic<size_t> mNumWork;
		std::mutex _mutex;
		std::vector<std::thread> mThreads;
		std::string mPoolName;
		int mThreadByCore;

		std::vector<std::shared_ptr<WorkItem>> mAllItems;
		void cleanupDoneItems();
	};
}

#endif
