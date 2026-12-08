#include "Platform.h"

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "Paths.h"
#include "Window.h"

namespace Utils
{
	namespace Platform
	{

		ProcessStartInfo::ProcessStartInfo()
		{
			window = nullptr;
			waitForExit = true;
			showWindow = true;
			stderrFilename = "es_launch_stderr.log";
			stdoutFilename = "es_launch_stdout.log";
		}

		ProcessStartInfo::ProcessStartInfo(const std::string& cmd)
		{
			command = cmd;
			window = nullptr;
			waitForExit = true;
			showWindow = true;
			stderrFilename = "es_launch_stderr.log";
			stdoutFilename = "es_launch_stdout.log";
		}

		// The shell wrappers used to launch a game can be re-parented and can leave the emulator in
		// another process group. Snapshot the tree under the shell before signalling it, so a
		// quit from the control center or the exit hotkey also stops the emulator itself.
		static std::vector<pid_t> processTree(pid_t root)
		{
			std::map<pid_t, pid_t> parents;
			DIR* proc = opendir("/proc");
			if (proc != nullptr)
			{
				while (dirent* entry = readdir(proc))
				{
					if (entry->d_name[0] < '0' || entry->d_name[0] > '9')
						continue;

					const pid_t pid = static_cast<pid_t>(std::strtol(entry->d_name, nullptr, 10));
					std::ifstream status(std::string("/proc/") + entry->d_name + "/status");
					std::string line;
					while (std::getline(status, line))
					{
						if (line.rfind("PPid:", 0) == 0)
						{
							parents[pid] = static_cast<pid_t>(std::strtol(line.c_str() + 5, nullptr, 10));
							break;
						}
					}
				}
				closedir(proc);
			}

			std::vector<pid_t> tree{ root };
			std::set<pid_t> seen{ root };
			bool changed = true;
			while (changed)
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

		static std::vector<pid_t> matchingProcesses(const std::string& match)
		{
			std::vector<pid_t> result;
			if (match.empty())
				return result;

			DIR* proc = opendir("/proc");
			if (proc == nullptr)
				return result;

			while (dirent* entry = readdir(proc))
			{
				if (entry->d_name[0] < '0' || entry->d_name[0] > '9')
					continue;

				const pid_t pid = static_cast<pid_t>(std::strtol(entry->d_name, nullptr, 10));
				if (pid == getpid())
					continue;

				std::ifstream cmdline(std::string("/proc/") + entry->d_name + "/cmdline", std::ios::binary);
				std::string args((std::istreambuf_iterator<char>(cmdline)), std::istreambuf_iterator<char>());
				if (args.find(match) != std::string::npos)
					result.push_back(pid);
			}
			closedir(proc);
			return result;
		}

		static std::vector<pid_t> matchingLaunchId(const std::string& launchId)
		{
			std::vector<pid_t> result;
			if (launchId.empty())
				return result;

			const std::string needle = "ES_RE_LAUNCH_ID=" + launchId;
			DIR* proc = opendir("/proc");
			if (proc == nullptr)
				return result;

			while (dirent* entry = readdir(proc))
			{
				if (entry->d_name[0] < '0' || entry->d_name[0] > '9')
					continue;

				const pid_t pid = static_cast<pid_t>(std::strtol(entry->d_name, nullptr, 10));
				if (pid == getpid())
					continue;

				std::ifstream environ(std::string("/proc/") + entry->d_name + "/environ", std::ios::binary);
				std::string vars((std::istreambuf_iterator<char>(environ)), std::istreambuf_iterator<char>());
				if (vars.find(needle) != std::string::npos)
					result.push_back(pid);
			}
			closedir(proc);
			return result;
		}

		static void addProcesses(std::vector<pid_t>& tree, const std::vector<pid_t>& extra)
		{
			for (pid_t pid : extra)
				if (std::find(tree.begin(), tree.end(), pid) == tree.end())
					tree.push_back(pid);
		}

		static void signalTree(const std::vector<pid_t>& tree, int signal)
		{
			for (pid_t pid : tree)
				kill(pid, signal);
		}

		// The shell pipeline that wraps the game must keep running while the game is paused:
		// stopping its head/read processes fills the pipe and blocks the emulator on stdout.
		static bool isPipeOrShell(pid_t pid)
		{
			static const std::set<std::string> names = { "sh", "bash", "dash", "head", "read", "cat", "tee", "sleep" };
			std::ifstream comm(std::string("/proc/") + std::to_string(pid) + "/comm");
			std::string name;
			comm >> name;
			return names.count(name) != 0;
		}

		static bool isAppImageRuntime(pid_t pid)
		{
			std::error_code ec;
			const auto exe = std::filesystem::read_symlink(std::string("/proc/") + std::to_string(pid) + "/exe", ec);
			return !ec && (exe.string().ends_with(".AppImage") || exe.filename().string() == "AppRun");
		}

		// The environment of ES, plus the variables in extra (NAME=value), for a child process. Built
		// before fork(): the child of a threaded process should only call async-signal-safe functions.
		class ChildEnvironment
		{
		  public:
			explicit ChildEnvironment(const std::vector<std::string>& extra)
			    : mStrings(extra)
			{
				for (char** var = ::environ; var != nullptr && *var != nullptr; var++)
				{
					std::string entry(*var);
					std::string name = entry.substr(0, entry.find('=') + 1);
					bool replaced = std::any_of(extra.cbegin(), extra.cend(), [&name](const std::string& e)
					    { return e.compare(0, name.size(), name) == 0; });
					if (!replaced)
						mStrings.push_back(entry);
				}

				for (auto& entry : mStrings)
					mPointers.push_back(entry.data());
				mPointers.push_back(nullptr);
			}

			char* const* get() const
			{
				return mPointers.data();
			}

		  private:
			std::vector<std::string> mStrings;
			std::vector<char*> mPointers;
		};

		// Runs cmd with /bin/sh in the current (child) process; never returns
		[[noreturn]] static void execShell(const std::string& cmd, const ChildEnvironment& env, int failure)
		{
			execle("/bin/sh", "sh", "-c", cmd.c_str(), (char*)NULL, env.get());   // NOLINT
			_exit(failure);
		}

		static int waitForChild(pid_t pid)
		{
			int status = 0;
			while (waitpid(pid, &status, 0) < 0)
				if (errno != EINTR)
					return 1;

			return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
		}

		// Like system(), but the command runs in a process group of its own that is stopped when
		// stopRequested() says so
		static int runStoppable(const std::string& cmd, const ChildEnvironment& env, const std::string& match, const std::string& launchId,
		    const std::function<void()>& tick, const std::function<bool()>& stopRequested,
		    std::function<void(bool)>* pauseProcess)
		{
			pid_t pid = fork();
			if (pid == 0)
			{
				setpgid(0, 0);
				execShell(cmd, env, 127);
			}
			if (pid < 0)
				return 1;

			setpgid(pid, pid);   // also from here: the child may not have run yet

			if (pauseProcess != nullptr)
			{
				auto pausedPids = std::make_shared<std::vector<pid_t>>();
				*pauseProcess = [pid, match, launchId, pausedPids](bool paused)
				{
					if (!paused)
					{
						for (pid_t process : *pausedPids)
						{
							kill(process, SIGCONT);
							LOG(LogDebug) << "ControlCenter:   resume " << process;
						}
						LOG(LogInfo) << "ControlCenter: resuming " << pausedPids->size() << " process(es)";
						pausedPids->clear();
						return;
					}

					std::vector<pid_t> tree = processTree(pid);
					addProcesses(tree, matchingProcesses(match));
					addProcesses(tree, matchingLaunchId(launchId));

					std::vector<pid_t> game;
					std::vector<pid_t> appImages;
					for (pid_t process : tree)
					{
						if (isPipeOrShell(process))
							continue;
						if (isAppImageRuntime(process))
							appImages.push_back(process);
						else
							game.push_back(process);
					}
					if (game.empty())
						game = std::move(appImages);

					// A second pause (after the save chord) adds to the list: SIGSTOP does not nest,
					// and the resume must reach every process stopped since the panel opened.
					for (pid_t process : game)
						if (std::find(pausedPids->begin(), pausedPids->end(), process) == pausedPids->end())
							pausedPids->push_back(process);
					LOG(LogInfo) << "ControlCenter: pausing " << game.size() << " process(es)";
					for (pid_t process : game)
					{
						std::ifstream comm("/proc/" + std::to_string(process) + "/comm");
						std::string name;
						comm >> name;
						LOG(LogDebug) << "ControlCenter:   pause " << process << " " << name;
					}
					signalTree(game, SIGSTOP);
				};
			}

			bool stopping = false;
			std::vector<pid_t> tree;
			auto killAt = std::chrono::steady_clock::now();
			int status = 0;

			while (true)
			{
				pid_t done = waitpid(pid, &status, WNOHANG);
				if (done == pid)
					break;
				if (done < 0 && errno != EINTR)
					return 1;

				if (!stopping && tick)
					tick();

				if (!stopping && stopRequested())
				{
					LOG(LogInfo) << "Closing the emulator";
					stopping = true;
					tree = processTree(pid);
					addProcesses(tree, matchingProcesses(match));
					addProcesses(tree, matchingLaunchId(launchId));
					signalTree(tree, SIGTERM);
					kill(-pid, SIGTERM);
					killAt = std::chrono::steady_clock::now() + std::chrono::seconds(5);
				}
				else if (stopping && std::chrono::steady_clock::now() >= killAt)
				{
					addProcesses(tree, matchingProcesses(match));
					addProcesses(tree, matchingLaunchId(launchId));
					signalTree(tree, SIGKILL);
					kill(-pid, SIGKILL);
					killAt += std::chrono::hours(1);
				}

				usleep(50 * 1000);
			}

			// the emulator was closed on purpose: not an error for the player
			if (stopping)
			{
				// wrappers (AppRun, launcher scripts) can ignore SIGTERM and outlive the game
				addProcesses(tree, matchingProcesses(match));
				signalTree(tree, SIGKILL);
				kill(-pid, SIGKILL);
				return 0;
			}

			return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
		}

		int ProcessStartInfo::run() const
		{
			if (command.empty())
				return 1;

			if (window != nullptr)
				window->renderSplashScreen();

			// The log files reach the shell as environment variables, not spliced into the command
			// line: their paths come from $XDG_STATE_HOME or $HOME, and must never be read as shell code
			std::string stderrLog = "/dev/null";
			std::string stdoutLog = "/dev/null";
			if (Log::enabled())
			{
				stderrLog = Utils::FileSystem::combine(Paths::getLogPath(), stderrFilename);
				stdoutLog = Utils::FileSystem::combine(Paths::getLogPath(), stdoutFilename);
			}

			const ChildEnvironment env({ "ES_LAUNCH_STDERR=" + stderrLog, "ES_LAUNCH_STDOUT=" + stdoutLog });
			const std::string cmdOutput = "((((" + command + " 2> \"$ES_LAUNCH_STDERR\" ; echo $? >&3) | head -300 > \"$ES_LAUNCH_STDOUT\") 3>&1) | (read xs; exit $xs))";

			if (waitForExit && stopRequested)
				return runStoppable(cmdOutput, env, processMatch, launchId, tick, stopRequested, &pauseProcess);

			pid_t ret = fork();
			if (ret == 0)
			{
				if (waitForExit)
					execShell(cmdOutput, env, 127);

				// detached: a grandchild runs the command, adopted by init once this child exits
				if (fork() == 0)
					execShell(cmdOutput, env, 1);
				_exit(0);
			}
			if (ret < 0)
				return 1;

			int status = waitForChild(ret);   // keep calm and kill zombies
			return waitForExit ? status : 0;
		}

	}   // namespace Platform
}   // namespace Utils
