#pragma once
#ifndef ES_CORE_UTILS_PLATFORM_PROCESS_TREE_H
#define ES_CORE_UTILS_PLATFORM_PROCESS_TREE_H

#include <sys/types.h>

#include <string>
#include <vector>

namespace Utils
{
	namespace Platform
	{
		// The processes of a running game, found in /proc, for ProcessStartInfo::run()
		// (PlatformProcess.cpp). root is the shell that runs the game command.

		// root and the processes below it. The shell wrappers used to launch a game can be
		// re-parented and can leave the emulator in another process group: this is a snapshot
		// taken before signalling it, so a quit also stops the emulator itself.
		std::vector<pid_t> processTree(pid_t root);

		// Adds to tree the processes whose command line contains match, and those whose
		// environment has ES_RE_LAUNCH_ID=launchId: they escaped the tree through a double fork.
		// An empty match or launchId finds nothing.
		void addMatchingProcesses(std::vector<pid_t>& tree, const std::string& match, const std::string& launchId);

		// The game itself in tree: not the shells and pipes that wrap it, and an AppImage runtime
		// only when nothing else is found.
		std::vector<pid_t> gameProcesses(const std::vector<pid_t>& tree);

		// Completes tree with addMatchingProcesses(), then sends signal to each of its processes
		// and to the process group of root.
		void signalGame(std::vector<pid_t>& tree, pid_t root, const std::string& match, const std::string& launchId, int signal);

		// Stops the game's processes with SIGSTOP and adds them to paused. The shells and pipes
		// that wrap the game keep running, and an AppImage runtime is only stopped when nothing
		// else is found. Pausing twice adds to paused, since SIGSTOP does not nest.
		void pauseGame(std::vector<pid_t>& paused, pid_t root, const std::string& match, const std::string& launchId);

		// Sends SIGCONT to every paused process and empties paused.
		void resumeGame(std::vector<pid_t>& paused);
	}   // namespace Platform
}   // namespace Utils

#endif   // ES_CORE_UTILS_PLATFORM_PROCESS_TREE_H
