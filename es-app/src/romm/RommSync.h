#pragma once
#ifndef ES_APP_ROMM_ROMM_SYNC_H
#define ES_APP_ROMM_ROMM_SYNC_H

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

class Window;

namespace Romm
{
// Background synchronization of the RomM library into the local snapshot.
// The running game lists are not modified: the snapshots are read by the next
// load of the systems (ES start or "APPLY LIBRARY CHANGES" in the RomM menu).
class RommSync
{
  public:
	static void start(Window* window);   // ES startup
	static void stop();                  // ES shutdown: cancels and joins

	static bool requestSync(bool full = false);
	static bool isRunning()
	{
		return sRunning;
	}
	static void cancel();

	static std::string getStatus();
	static bool hasPendingChanges()
	{
		return sPendingChanges;
	}
	static void clearPendingChanges()
	{
		sPendingChanges = false;
	}

	static Window* getWindow()
	{
		return sWindow;
	}

  private:
	static void run(bool full);
	static void setStatus(const std::string& status);
	static void notify(const std::string& message);

	static Window* sWindow;
	static std::thread sThread;
	static std::mutex sMutex;
	static std::string sStatus;
	static std::atomic<bool> sRunning;
	static std::atomic<bool> sCancel;
	static std::atomic<bool> sPendingChanges;
};

// Absolute URL path of a cover on the server (external URLs are never fetched).
std::string coverPath(const std::string& coverUrl);
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_SYNC_H
