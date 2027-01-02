#pragma once
#ifndef ES_APP_ROMM_ROMM_SYNC_H
#define ES_APP_ROMM_ROMM_SYNC_H

#include <string>

class Window;

namespace Romm
{
	// The synchronization of the library of RomM, in the background (rust/es-utils/src/romm_library.rs). The lists of
	// games do not change: they read what it keeps the next time they are loaded.
	class RommSync
	{
	  public:
		static void start(Window* window);   // at the start of ES
		static void stop();                  // at its end: waits for the synchronization

		static bool requestSync(bool full = false);   // false if it is already being done. It is always a full one
		static bool isRunning();
		static void cancel();

		static std::string getStatus();

		// Where to show the messages, or null
		static Window* getWindow();
	};

	// The path of a media on the server. Empty if it is somewhere else: ES never downloads it
	std::string coverPath(const std::string& coverUrl);
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_SYNC_H
