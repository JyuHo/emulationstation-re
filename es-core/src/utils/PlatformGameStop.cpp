// Closing a game without cutting its saves: see PlatformGameStop.h.
#include "utils/PlatformGameStop.h"

#include <signal.h>
#include <unistd.h>

#include <algorithm>
#include <utility>

#include "es_rust_game_processes.h"
#include "utils/PlatformProcessTree.h"

namespace Utils
{
	namespace Platform
	{
		bool isProcessRunning(pid_t pid)
		{
			return es_process_is_running({}, pid);
		}

		GameStop::GameStop(pid_t root, std::string match, std::string launchId)
		    : mRoot(root), mMatch(std::move(match)), mLaunchId(std::move(launchId))
		{
		}

		void GameStop::request()
		{
			mRequested = true;
			mKillAt = std::chrono::steady_clock::now() + std::chrono::seconds(5);
			mTree = processTree(mRoot);
			addMatchingProcesses(mTree, mMatch, mLaunchId);
			mGame = gameProcesses(mTree);
			for (pid_t process : mGame)
				kill(process, SIGTERM);
		}

		bool GameStop::isRequested() const
		{
			return mRequested;
		}

		void GameStop::follow()
		{
			if (!mKilled && isLate())
			{
				mKilled = true;
				signalGame(mTree, mRoot, mMatch, mLaunchId, SIGKILL);
			}
			else if (!mShellEnded && !isGameRunning())
			{
				// a script can keep the shell waiting, or start the game again
				mShellEnded = true;
				kill(-mRoot, SIGTERM);
			}
		}

		void GameStop::finish()
		{
			while (isGameRunning() && !isLate())
				usleep(50 * 1000);
			signalGame(mTree, mRoot, mMatch, "", SIGKILL);
		}

		bool GameStop::isGameRunning() const
		{
			return std::any_of(mGame.begin(), mGame.end(), isProcessRunning);
		}

		bool GameStop::isLate() const
		{
			return std::chrono::steady_clock::now() >= mKillAt;
		}
	}   // namespace Platform
}   // namespace Utils
