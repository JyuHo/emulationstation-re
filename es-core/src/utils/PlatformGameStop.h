#pragma once
#ifndef ES_CORE_UTILS_PLATFORM_GAME_STOP_H
#define ES_CORE_UTILS_PLATFORM_GAME_STOP_H

#include <sys/types.h>

#include <chrono>
#include <string>
#include <vector>

namespace Utils
{
	namespace Platform
	{
		// False once the process has exited, even before its parent has read its exit code.
		bool isProcessRunning(pid_t pid);

		// Closes a running game for ProcessStartInfo::run(). The game gets SIGTERM a single time
		// and has five seconds to save: RetroArch quits without saving at the second SIGTERM.
		// The shells and the AppImage runtime around it are left alone until the game is over.
		class GameStop
		{
		  public:
			// root is the shell that runs the game; see addMatchingProcesses() for the others
			GameStop(pid_t root, std::string match, std::string launchId);

			void request();
			bool isRequested() const;
			// To call while the shell runs: ends it once the game is over, and kills what is
			// still there after the five seconds.
			void follow();
			// To call once the shell has exited: gives what is left of the five seconds to a game
			// that escaped it, then kills the wrappers that ignore SIGTERM.
			void finish();

		  private:
			bool isGameRunning() const;
			bool isLate() const;

			pid_t mRoot;
			std::string mMatch;
			std::string mLaunchId;
			std::vector<pid_t> mTree;
			std::vector<pid_t> mGame;
			std::chrono::steady_clock::time_point mKillAt;
			bool mRequested = false;
			bool mShellEnded = false;
			bool mKilled = false;
		};
	}   // namespace Platform
}   // namespace Utils

#endif   // ES_CORE_UTILS_PLATFORM_GAME_STOP_H
