#include "Platform.h"

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <cerrno>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "utils/FileSystemUtil.h"
#include "utils/PlatformProcessTree.h"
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
		    : ProcessStartInfo()
		{
			command = cmd;
		}

		// The launch logs, opened by ES and handed to the shell as file descriptors 3 (stdout) and 4
		// (stderr): their paths come from $HOME or $XDG_STATE_HOME, and never appear in the command
		class LaunchLogs
		{
		  public:
			LaunchLogs(const std::string& stdoutPath, const std::string& stderrPath)
			{
				mStdout = open(stdoutPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
				mStderr = open(stderrPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
			}

			~LaunchLogs()
			{
				if (mStdout >= 0)
					close(mStdout);
				if (mStderr >= 0)
					close(mStderr);
			}

			LaunchLogs(const LaunchLogs&) = delete;
			LaunchLogs& operator=(const LaunchLogs&) = delete;

			// In the child, after fork(): only async-signal-safe calls
			void install() const
			{
				placeAt(mStdout, STDOUT_LOG_FD);
				placeAt(mStderr, STDERR_LOG_FD);
			}

			static constexpr int STDOUT_LOG_FD = 3;
			static constexpr int STDERR_LOG_FD = 4;

		  private:
			static void placeAt(int fd, int target)
			{
				if (fd < 0)
					fd = open("/dev/null", O_WRONLY | O_CLOEXEC);
				if (fd == target)
					fcntl(fd, F_SETFD, 0);   // keep it across exec
				else
					dup2(fd, target);   // the copy is not close-on-exec
			}

			int mStdout = -1;
			int mStderr = -1;
		};

		// Runs cmd with /bin/sh in the current (child) process; never returns
		[[noreturn]] static void execShell(const std::string& cmd, const LaunchLogs& logs, int failure)
		{
			logs.install();
			execl("/bin/sh", "sh", "-c", cmd.c_str(), (char*)NULL);   // NOLINT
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
		// stopRequested() says so. The loop polls every 50 ms: it calls tick() and stopRequested()
		// until the shell exits. A stop sends SIGTERM to the game (its process tree, the processes
		// that escaped it, and the shell's group), then SIGKILL 5 seconds later if it still runs.
		// pauseProcess receives the control center's pause: see pauseGame() and resumeGame().
		static int runStoppable(const std::string& cmd, const LaunchLogs& logs, const std::string& match, const std::string& launchId,
		    const std::function<void()>& tick, const std::function<bool()>& stopRequested,
		    std::function<void(bool)>* pauseProcess)
		{
			pid_t pid = fork();
			if (pid == 0)
			{
				setpgid(0, 0);
				execShell(cmd, logs, 127);
			}
			if (pid < 0)
				return 1;

			setpgid(pid, pid);   // also from here: the child may not have run yet

			if (pauseProcess != nullptr)
			{
				auto pausedPids = std::make_shared<std::vector<pid_t>>();
				*pauseProcess = [pid, match, launchId, pausedPids](bool paused)
				{
					if (paused)
						pauseGame(*pausedPids, pid, match, launchId);
					else
						resumeGame(*pausedPids);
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
					signalGame(tree, pid, match, launchId, SIGTERM);
					killAt = std::chrono::steady_clock::now() + std::chrono::seconds(5);
				}
				else if (stopping && std::chrono::steady_clock::now() >= killAt)
				{
					signalGame(tree, pid, match, launchId, SIGKILL);
					killAt += std::chrono::hours(1);
				}

				usleep(50 * 1000);
			}

			// the emulator was closed on purpose: not an error for the player
			if (stopping)
			{
				// wrappers (AppRun, launcher scripts) can ignore SIGTERM and outlive the game
				signalGame(tree, pid, match, "", SIGKILL);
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

			std::string stdoutLog = "/dev/null";
			std::string stderrLog = "/dev/null";
			if (Log::enabled())
			{
				stdoutLog = Utils::FileSystem::combine(Paths::getLogPath(), stdoutFilename);
				stderrLog = Utils::FileSystem::combine(Paths::getLogPath(), stderrFilename);
			}

			// fd 3 is the stdout log and fd 4 the stderr log; fd 5 carries the exit code out of the pipeline.
			// From the inside out: the command writes its errors to the stderr log and gets none of
			// the extra descriptors; its exit code is echoed to fd 5 while head keeps the first 300
			// lines of its output for the stdout log. The outer read takes the code back from fd 5 and
			// exits with it, so the pipeline returns the command's own exit code, not head's.
			const LaunchLogs logs(stdoutLog, stderrLog);
			const std::string cmdOutput = "((((" + command + " 2>&4 3>&- 4>&- 5>&- ; echo $? >&5) | head -300 >&3) 5>&1) | (read xs; exit $xs))";

			if (waitForExit && stopRequested)
				return runStoppable(cmdOutput, logs, processMatch, launchId, tick, stopRequested, &pauseProcess);

			// Without stopRequested: waitForExit waits for the command in a child, as system() would;
			// otherwise the command is detached and run() returns 0 at once.
			pid_t ret = fork();
			if (ret == 0)
			{
				if (waitForExit)
					execShell(cmdOutput, logs, 127);

				// detached: a grandchild runs the command, adopted by init once this child exits
				if (fork() == 0)
					execShell(cmdOutput, logs, 1);
				_exit(0);
			}
			if (ret < 0)
				return 1;

			int status = waitForChild(ret);   // keep calm and kill zombies
			return waitForExit ? status : 0;
		}

	}   // namespace Platform
}   // namespace Utils
