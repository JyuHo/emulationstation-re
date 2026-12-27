#include "utils/PlatformProcessTree.h"

#include <dirent.h>
#include <signal.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include "Log.h"

namespace Utils
{
	namespace Platform
	{
		namespace
		{
			// The processes listed in /proc: its numbered folders.
			std::vector<pid_t> listProcesses()
			{
				std::vector<pid_t> processes;
				DIR* proc = opendir("/proc");
				if (proc == nullptr)
					return processes;

				while (dirent* entry = readdir(proc))
					if (entry->d_name[0] >= '0' && entry->d_name[0] <= '9')
						processes.push_back(static_cast<pid_t>(std::strtol(entry->d_name, nullptr, 10)));
				closedir(proc);
				return processes;
			}

			std::string procPath(pid_t pid, const char* file)
			{
				return "/proc/" + std::to_string(pid) + "/" + file;
			}

			// The processes but ES whose /proc/<pid>/<file> contains needle; none for an empty needle.
			std::vector<pid_t> processesWith(const char* file, const std::string& needle)
			{
				std::vector<pid_t> result;
				if (needle.empty())
					return result;

				for (pid_t pid : listProcesses())
				{
					if (pid == getpid())
						continue;
					std::ifstream in(procPath(pid, file), std::ios::binary);
					// not istreambuf_iterator: it throws when the process ends during the read
					std::ostringstream content;
					content << in.rdbuf();
					if (content.str().find(needle) != std::string::npos)
						result.push_back(pid);
				}
				return result;
			}

			// The PPid line of /proc/<pid>/status; -1 when the process is already gone.
			pid_t parentOf(pid_t pid)
			{
				std::ifstream status(procPath(pid, "status"));
				std::string line;
				while (std::getline(status, line))
					if (line.rfind("PPid:", 0) == 0)
						return static_cast<pid_t>(std::strtol(line.c_str() + 5, nullptr, 10));
				return -1;
			}

			// /proc/<pid>/comm: empty when the process is gone
			std::string processName(pid_t pid)
			{
				std::ifstream comm(procPath(pid, "comm"));
				std::string name;
				comm >> name;
				return name;
			}

			void addMissing(std::vector<pid_t>& processes, const std::vector<pid_t>& extra)
			{
				for (pid_t pid : extra)
					if (std::find(processes.begin(), processes.end(), pid) == processes.end())
						processes.push_back(pid);
			}

			// The shell pipeline that wraps the game must keep running while the game is paused:
			// stopping its head/read processes fills the pipe and blocks the emulator on stdout.
			bool isPipeOrShell(pid_t pid)
			{
				static const std::set<std::string> names = { "sh", "bash", "dash", "head", "read", "cat", "tee", "sleep" };
				return names.count(processName(pid)) != 0;
			}

			void signalProcesses(const std::vector<pid_t>& processes, int signal)
			{
				for (pid_t pid : processes)
					kill(pid, signal);
			}

			bool isAppImageRuntime(pid_t pid)
			{
				std::error_code ec;
				const auto exe = std::filesystem::read_symlink(procPath(pid, "exe"), ec);
				return !ec && (exe.string().ends_with(".AppImage") || exe.filename().string() == "AppRun");
			}
		}   // namespace

		std::vector<pid_t> processTree(pid_t root)
		{
			std::map<pid_t, pid_t> parents;
			for (pid_t pid : listProcesses())
			{
				const pid_t parent = parentOf(pid);
				if (parent >= 0)
					parents[pid] = parent;
			}

			std::vector<pid_t> tree{ root };
			std::set<pid_t> seen{ root };
			for (bool changed = true; changed;)
			{
				changed = false;
				for (const auto& [pid, parent] : parents)
				{
					if (seen.count(pid) == 0 && seen.count(parent) != 0)
					{
						seen.insert(pid);
						tree.push_back(pid);
						changed = true;
					}
				}
			}
			return tree;
		}

		void addMatchingProcesses(std::vector<pid_t>& tree, const std::string& match, const std::string& launchId)
		{
			addMissing(tree, processesWith("cmdline", match));
			addMissing(tree, processesWith("environ", launchId.empty() ? "" : "ES_RE_LAUNCH_ID=" + launchId));
		}

		std::vector<pid_t> gameProcesses(const std::vector<pid_t>& tree)
		{
			std::vector<pid_t> game;
			std::vector<pid_t> appImages;
			for (pid_t process : tree)
			{
				if (!isPipeOrShell(process))
					(isAppImageRuntime(process) ? appImages : game).push_back(process);
			}
			return game.empty() ? appImages : game;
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
