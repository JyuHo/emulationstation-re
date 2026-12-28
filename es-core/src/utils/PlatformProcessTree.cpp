// The signals to the programs of a game. They are found in rust/es-utils/src/game_processes.rs.
#include "utils/PlatformProcessTree.h"

#include <signal.h>
#include <unistd.h>

#include <algorithm>

#include "Log.h"
#include "es_rust_game_processes.h"
#include "utils/RustText.h"

namespace Utils
{
	namespace Platform
	{
		namespace
		{
			const EsText PROC = {};   // the real one

			void addProcess(void* out, int32_t pid) noexcept
			{
				static_cast<std::vector<pid_t>*>(out)->push_back(pid);
			}

			void addMissing(std::vector<pid_t>& processes, const std::vector<pid_t>& extra)
			{
				for (pid_t pid : extra)
					if (std::find(processes.begin(), processes.end(), pid) == processes.end())
						processes.push_back(pid);
			}

			void signalProcesses(const std::vector<pid_t>& processes, int signal)
			{
				for (pid_t pid : processes)
					kill(pid, signal);
			}

			std::string processName(pid_t pid)
			{
				std::string name;
				es_process_name(PROC, pid, &name, RustText::append);
				return name;
			}
		}   // namespace

		std::vector<pid_t> processTree(pid_t root)
		{
			std::vector<pid_t> tree;
			es_process_tree(PROC, root, &tree, addProcess);
			return tree;
		}

		void addMatchingProcesses(std::vector<pid_t>& tree, const std::string& match, const std::string& launchId)
		{
			std::vector<pid_t> found;
			es_processes_matching(PROC, getpid(), RustText::view(match), RustText::view(launchId), &found, addProcess);
			addMissing(tree, found);
		}

		std::vector<pid_t> gameProcesses(const std::vector<pid_t>& tree)
		{
			std::vector<pid_t> game;
			es_processes_of_game(PROC, { tree.data(), tree.size() }, &game, addProcess);
			return game;
		}

		void signalGame(std::vector<pid_t>& tree, pid_t root, const std::string& match, const std::string& launchId, int signal)
		{
			addMatchingProcesses(tree, match, launchId);
			signalProcesses(tree, signal);
			kill(-root, signal);
		}

		void pauseGame(std::vector<pid_t>& paused, pid_t root, const std::string& match, const std::string& launchId)
		{
			std::vector<pid_t> tree = processTree(root);
			addMatchingProcesses(tree, match, launchId);

			const std::vector<pid_t> game = gameProcesses(tree);
			addMissing(paused, game);
			LOG(LogInfo) << "ControlCenter: pausing " << game.size() << " process(es)";
			for (pid_t process : game)
				LOG(LogDebug) << "ControlCenter:   pause " << process << " " << processName(process);
			signalProcesses(game, SIGSTOP);
		}

		void resumeGame(std::vector<pid_t>& paused)
		{
			for (pid_t process : paused)
			{
				kill(process, SIGCONT);
				LOG(LogDebug) << "ControlCenter:   resume " << process;
			}
			LOG(LogInfo) << "ControlCenter: resuming " << paused.size() << " process(es)";
			paused.clear();
		}
	}   // namespace Platform
}   // namespace Utils
