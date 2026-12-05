#include "Platform.h"

#include <SDL3/SDL_events.h>

#include <sys/types.h>
#include <unistd.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/stat.h>
#include <arpa/inet.h>
#include <sys/wait.h>
#include <unistd.h>

#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include "Window.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "Scripting.h"
#include "Paths.h"
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "renderers/Renderer.h"

// #define DEVTEST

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

		// Like system(), but the command runs in a process group of its own that is stopped when
		// stopRequested() says so
		static int runStoppable(const std::string& cmd, const std::string& match, const std::string& launchId,
		    const std::function<void()>& tick, const std::function<bool()>& stopRequested,
		    std::function<void(bool)>* pauseProcess)
		{
			pid_t pid = fork();
			if (pid == 0)
			{
				setpgid(0, 0);
				execl("/bin/sh", "sh", "-c", cmd.c_str(), (char *) NULL);
				_exit(127);
			}
			if (pid < 0)
				return 1;

			setpgid(pid, pid); // also from here: the child may not have run yet

			if (pauseProcess != nullptr)
			{
				*pauseProcess = [pid, match, launchId](bool paused)
				{
					std::vector<pid_t> tree = processTree(pid);
					addProcesses(tree, matchingProcesses(match));
					addProcesses(tree, matchingLaunchId(launchId));

					std::vector<pid_t> game;
					for (pid_t process : tree)
						if (!isPipeOrShell(process))
							game.push_back(process);

					LOG(LogInfo) << "ControlCenter: " << (paused ? "pausing " : "resuming ") << game.size() << " process(es)";
					for (pid_t process : game)
					{
						std::ifstream comm("/proc/" + std::to_string(process) + "/comm");
						std::string name;
						comm >> name;
						LOG(LogDebug) << "ControlCenter:   " << process << " " << name;
					}
					signalTree(game, paused ? SIGSTOP : SIGCONT);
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

			std::string cmd_utf8 = command;

			// getting the output when in a pipe is not easy...
			// https://stackoverflow.com/questions/1221833/pipe-output-and-capture-exit-status-in-bash
			std::string cmdOutput = "((((" + cmd_utf8 + " 2> " + Utils::String::shellQuote(Utils::FileSystem::combine(Paths::getLogPath(), stderrFilename)) + " ; echo $? >&3) | head -300 > " + Utils::String::shellQuote(Utils::FileSystem::combine(Paths::getLogPath(), stdoutFilename)) + ") 3>&1) | (read xs; exit $xs))";
			if (!Log::enabled())
			  cmdOutput = "((((" + cmd_utf8 + " 2> /dev/null ; echo $? >&3) | head -300 > /dev/null) 3>&1) | (read xs; exit $xs))";

			if (waitForExit && stopRequested)
				return runStoppable(cmdOutput, processMatch, launchId, tick, stopRequested, &pauseProcess);

			if (waitForExit) {
			  int n = system(cmdOutput.c_str());
			  return WEXITSTATUS(n);
			}

			// fork the current process
			pid_t ret = fork();
			if (ret == 0)
			{
				ret = fork();
				if (ret == 0)
				{
					execl("/bin/sh", "sh", "-c", cmdOutput.c_str(), (char *) NULL);
					_exit(1); // execl failed
				}
				_exit(0); // exit the child process
			}
			else
			{
				if (ret > 0)
				{
					int status;
					waitpid(ret, &status, 0); // keep calm and kill zombies
				}
			}

			return 0;
		}

		int runShutdownCommand()
		{
			return system("systemctl poweroff");
		}

		int runRestartCommand()
		{
			return system("systemctl reboot");
		}

		static QuitMode quitMode = QuitMode::QUIT;

		int quitES(QuitMode mode)
		{
			quitMode = mode;

			switch (quitMode)
			{
			case QuitMode::REBOOT:
			case QuitMode::FAST_REBOOT:
				Scripting::fireEvent("quit", "reboot");
				Scripting::fireEvent("reboot");
				break;

			case QuitMode::SHUTDOWN:
			case QuitMode::FAST_SHUTDOWN:
				Scripting::fireEvent("quit", "shutdown");
				Scripting::fireEvent("shutdown");
				break;
			default:
				break;
			}

			SDL_Event* quit = new SDL_Event();
			quit->type = SDL_EVENT_QUIT;
			SDL_PushEvent(quit);
			return 0;
		}

		void touch(const std::string& filename)
		{
			int fd = open(filename.c_str(), O_CREAT | O_WRONLY, 0644);
			if (fd >= 0)
				close(fd);

			// system(("touch " + filename).c_str());
		}

		void processQuitMode()
		{

			switch (quitMode)
			{
			case QuitMode::QUIT:
				Scripting::fireEvent("quit");
				break;

			case QuitMode::RESTART:
				LOG(LogInfo) << "Restarting EmulationStation";
				break;
			case QuitMode::REBOOT:
			case QuitMode::FAST_REBOOT:
				LOG(LogInfo) << "Rebooting system";
				touch(Paths::getRuntimePath() + "/reboot.please");
				runRestartCommand();
				break;
			case QuitMode::SHUTDOWN:
			case QuitMode::FAST_SHUTDOWN:
				LOG(LogInfo) << "Shutting system down";
				touch(Paths::getRuntimePath() + "/shutdown.please");
				runShutdownCommand();
				break;
			}
		}

		void restartIfRequested(char* argv[])
		{
			if (quitMode != QuitMode::RESTART)
				return;

			// The new instance reopens the log, the controllers, the HTTP port...: none of ours may leak into it
			close_range(3, ~0U, CLOSE_RANGE_CLOEXEC);

			// Start the binary now at our path, not /proc/self/exe: after an update, the package
			// manager has replaced the file, and /proc/self/exe would run the old, deleted one again.
			// Its link still names the path, with " (deleted)" appended once the file was replaced.
			char self[PATH_MAX];
			ssize_t length = readlink("/proc/self/exe", self, sizeof(self) - 1);
			if (length > 0)
			{
				std::string path(self, length);
				const std::string deleted = " (deleted)";
				if (path.size() > deleted.size() && path.compare(path.size() - deleted.size(), deleted.size(), deleted) == 0)
					path.resize(path.size() - deleted.size());

				execv(path.c_str(), argv);
			}

			execvp(argv[0], argv);
			execv("/proc/self/exe", argv); // the binary is gone from its path: same version again
			fprintf(stderr, "EmulationStation: restart failed: %s\n", strerror(errno));
		}

		bool isFastShutdown()
		{
			return quitMode == QuitMode::FAST_REBOOT || quitMode == QuitMode::FAST_SHUTDOWN;
		}

		std::string queryIPAddress()
		{
#ifdef DEVTEST
			return "127.0.0.1";
#endif

			std::string result;

			struct ifaddrs* ifAddrStruct = NULL;
			struct ifaddrs* ifa = NULL;
			void* tmpAddrPtr = NULL;

			getifaddrs(&ifAddrStruct);

			for (ifa = ifAddrStruct; ifa != NULL; ifa = ifa->ifa_next)
			{
				if (!ifa->ifa_addr)
					continue;

				// check it is IP4 is a valid IP4 Address
				if (ifa->ifa_addr->sa_family == AF_INET)
				{
					tmpAddrPtr = &((struct sockaddr_in*)ifa->ifa_addr)->sin_addr;
					char addressBuffer[INET_ADDRSTRLEN];
					inet_ntop(AF_INET, tmpAddrPtr, addressBuffer, INET_ADDRSTRLEN);

					std::string ifName = ifa->ifa_name;
					if (ifName.find("eth") != std::string::npos || ifName.find("wlan") != std::string::npos || ifName.find("mlan") != std::string::npos || ifName.find("en") != std::string::npos || ifName.find("wl") != std::string::npos || ifName.find("p2p") != std::string::npos || ifName.find("usb") != std::string::npos)
					{
						result = std::string(addressBuffer);
						break;
					}
				}
			}
			// Seeking for ipv6 if no IPV4
			if (result.empty())
			{
				for (ifa = ifAddrStruct; ifa != NULL; ifa = ifa->ifa_next)
				{
					if (!ifa->ifa_addr)
						continue;

					// check it is IP6 is a valid IP6 Address
					if (ifa->ifa_addr->sa_family == AF_INET6)
					{
						tmpAddrPtr = &((struct sockaddr_in6*)ifa->ifa_addr)->sin6_addr;
						char addressBuffer[INET6_ADDRSTRLEN];
						inet_ntop(AF_INET6, tmpAddrPtr, addressBuffer, INET6_ADDRSTRLEN);

						// Skip IPv6 link-local address
						if (strncmp(addressBuffer, "fe80:", 5) == 0)
							continue;

						std::string ifName = ifa->ifa_name;
						if (ifName.find("eth") != std::string::npos || ifName.find("wlan") != std::string::npos || ifName.find("mlan") != std::string::npos || ifName.find("en") != std::string::npos || ifName.find("wl") != std::string::npos || ifName.find("p2p") != std::string::npos || ifName.find("usb") != std::string::npos)
						{
							result = std::string(addressBuffer);
							break;
						}
					}
				}
			}

			if (ifAddrStruct != NULL)
				freeifaddrs(ifAddrStruct);

			return result;

		}

		BatteryInformation queryBatteryInformation()
		{
			BatteryInformation ret;
			ret.hasBattery = false;
			ret.isCharging = false;
			ret.level = 0;

#ifdef DEVTEST
			ret.hasBattery = true;
			ret.isCharging = true;
			ret.level = 33;

			time_t     clockNow = time(0);
			struct tm  clockTstruct = *localtime(&clockNow);
			ret.level = clockTstruct.tm_min;

			return ret;
#endif


			static std::string batteryStatusPath;
			static std::string batteryCapacityPath;
			static std::string batteryCurrChargePath;
			static std::string batteryMaxChargePath;
			static std::string batteryCurrentPath;

			// Find battery path - only at the first call
			if (batteryStatusPath.empty())
			{
				std::string batteryRootPath;
				std::string fuelgaugeRootPath;
				std::string chargerRootPath;

				auto files = Utils::FileSystem::getDirContent("/sys/class/power_supply");
				for (auto file : files)
				{
					if ((Utils::String::toLower(file).find("/bat") != std::string::npos) && (batteryRootPath.empty()))
						batteryRootPath = file;

					// Qualcomm devices use "qcom-battery"
					if ((Utils::String::toLower(file).find("/qcom-battery") != std::string::npos) && (batteryRootPath.empty()))
						batteryRootPath = file;

					if ((Utils::String::toLower(file).find("fuel") != std::string::npos) && (fuelgaugeRootPath.empty()))
						fuelgaugeRootPath = file;

					if ((Utils::String::toLower(file).find("charger") != std::string::npos) && (chargerRootPath.empty()))
						chargerRootPath = file;
				}

				// Some laptops name their battery after the ACPI device (BAPM), so fall back to its type; skip pad batteries
				if (batteryRootPath.empty() && fuelgaugeRootPath.empty())
				{
					for (auto file : files)
					{
						if (Utils::String::trim(Utils::FileSystem::readAllText(file + "/type")) == "Battery" &&
							Utils::String::trim(Utils::FileSystem::readAllText(file + "/scope")) != "Device")
						{
							batteryRootPath = file;
							break;
						}
					}
				}

				// If there's no battery device, look for discrete charger and fuel gauge
				if (batteryRootPath.empty())
				{
					if (!fuelgaugeRootPath.empty())
					{
						batteryCurrChargePath = fuelgaugeRootPath + "/charge_now";
						batteryMaxChargePath = fuelgaugeRootPath + "/charge_full";
						batteryCapacityPath = ".";
						batteryCurrentPath = ".";
						// If there's a fuel gauge without "charge_now" or "charge_full" property, don't poll it
						if ((!Utils::FileSystem::exists(batteryCurrChargePath)) || (!Utils::FileSystem::exists(batteryMaxChargePath)))
						{
							batteryCurrChargePath = ".";
							batteryMaxChargePath = ".";
						}
					}
					if (!chargerRootPath.empty())
						batteryStatusPath = chargerRootPath + "/status";
					else
						batteryStatusPath = ".";
				}
				else
				{
					batteryStatusPath = batteryRootPath + "/status";
					batteryCapacityPath = batteryRootPath + "/capacity";
					batteryCurrentPath = batteryRootPath + "/current_avg";
				}
			}

			if ((batteryStatusPath.length() <= 1) && (batteryCurrChargePath.length() <= 1))
			{
				ret.hasBattery = false;
				ret.isCharging = false;
				ret.level = 0;
			}
			else
			{
				ret.hasBattery = true;
				std::string chargerStatus;
				chargerStatus = Utils::String::replace(Utils::FileSystem::readAllText(batteryStatusPath), "\n", "");
				ret.isCharging = ((chargerStatus != "Not charging") && (chargerStatus != "Discharging"));

				if (batteryCurrentPath.length() > 1 && Utils::FileSystem::exists(batteryCurrentPath))
				{
					int currentVal = Utils::String::toInteger(Utils::FileSystem::readAllText(batteryCurrentPath));
					if (currentVal > 0)
						ret.isCharging = true;
				}

				// If reading from fuel gauge, we have to calculate remaining charge
				if (batteryCapacityPath.length() <= 1)
				{
					if ((!batteryCurrChargePath.empty()) && (!batteryMaxChargePath.empty()))
					{
						float now = std::stof(Utils::FileSystem::readAllText(batteryCurrChargePath).c_str());
						float full = std::stof(Utils::FileSystem::readAllText(batteryMaxChargePath).c_str());
						ret.level = int(round((now / full) * 100));
					}
				}
				else
				{
					std::ifstream file(batteryCapacityPath);
					if (file.is_open())
					{
						std::string buffer;
						std::getline(file, buffer);
						file.close();
						if (!buffer.empty())
						{
							ret.level = Utils::String::toInteger(buffer);
						}
						else
						{
							LOG(LogError) << "Error reading: " << batteryCapacityPath;
						}
					}
					else
					{
						LOG(LogError) << "Error opening: " << batteryCapacityPath;
					}
				}
			}

			return ret;
		}

		bool isBuildroot()
		{
			static const bool cached = []() 
			{
				std::ifstream f("/etc/os-release");
				if (!f)
					return false;

				std::string line;
				while (std::getline(f, line))
					if (line == "ID=buildroot")
						return true;

				return false;
			}();

			return cached;
		}

		std::string getArchString()
		{
#if defined(__x86_64__)
			return "x86_64";
#elif defined(__aarch64__)
			// Raspberry Pi boards expose their model in the device tree
			std::string model = Utils::FileSystem::readAllText("/proc/device-tree/model");
			if (model.find("Raspberry Pi 5") != std::string::npos || model.find("Compute Module 5") != std::string::npos)
				return "rpi5";
			if (model.find("Raspberry Pi 4") != std::string::npos || model.find("Raspberry Pi 400") != std::string::npos || model.find("Compute Module 4") != std::string::npos)
				return "rpi4";
			return "aarch64";
#else
			return "";
#endif
		}

		unsigned long long getTotalSystemMemory() 
		{
			long pages = sysconf(_SC_PHYS_PAGES);
			long page_size = sysconf(_SC_PAGE_SIZE);
			if (pages == -1 || page_size == -1)
				return 0;
			
			return (unsigned long long)pages * (unsigned long long)page_size;
		}
	}
}
