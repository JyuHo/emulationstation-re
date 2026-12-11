// Unit tests for the game end pipe. Built with -DES_TESTS=ON, run with ctest.
// The shell line runs through a real /bin/sh with the descriptors ES gives it: the game's exit
// code must reach ES as soon as the game exits, even while a process it left keeps the shell
// waiting on the output pipe, and the shell must still exit with the game's own code.

#include "utils/PlatformGameEnd.h"

#include <fcntl.h>
#include <sys/wait.h>
#include <signal.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <optional>
#include <string>
#include <thread>

using namespace Utils::Platform;
using Clock = std::chrono::steady_clock;

static int failures = 0;

static void check(bool ok, const char* what)
{
	if (!ok)
	{
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

struct Result
{
	std::optional<int> code;   // what the pipe gave, and when
	long codeAfterMs = -1;
	int shellExit = -1;   // the shell's own exit code, and when
	long shellAfterMs = -1;
};

// Runs the game shell line for command, as runStoppable does, with fds 3 and 4 on /dev/null
static Result run(const std::string& command)
{
	GameEndPipe pipe;
	const auto start = Clock::now();
	const pid_t pid = fork();
	if (pid == 0)
	{
		setpgid(0, 0);
		const int null = open("/dev/null", O_WRONLY);
		dup2(null, 3);
		dup2(null, 4);
		pipe.install();
		execl("/bin/sh", "sh", "-c", gameShellLine(command).c_str(), static_cast<char*>(nullptr));
		_exit(127);
	}
	pipe.closeWriteEnd();

	auto since = [start]
	{ return static_cast<long>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count()); };
	Result result;
	int status = 0;
	while (waitpid(pid, &status, WNOHANG) == 0)
	{
		if (!result.code && (result.code = pipe.poll()))
			result.codeAfterMs = since();
		std::this_thread::sleep_for(std::chrono::milliseconds(20));
	}
	if (!result.code && (result.code = pipe.poll()))
		result.codeAfterMs = since();
	result.shellExit = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
	result.shellAfterMs = since();
	kill(-pid, SIGKILL);   // nothing of the test outlives it
	return result;
}

int main()
{
	// A game that exits 3 and leaves a child on the output pipe for 2 s: the code arrives at
	// once, while the shell waits for the child.
	Result left = run("sh -c 'sleep 2 & exit 3'");
	check(left.code == 3, "leftover: the pipe gives the game's code");
	check(left.codeAfterMs >= 0 && left.codeAfterMs < 1000, "leftover: the code arrives before the child ends");
	check(left.shellAfterMs >= 1800, "leftover: the shell still waits for the child (what ES no longer does)");
	check(left.shellExit == 3, "leftover: the shell exits with the game's code");

	// A plain game: the code and the shell's exit agree
	Result plain = run("sh -c 'exit 5'");
	check(plain.code == 5, "plain: the pipe gives the code");
	check(plain.shellExit == 5, "plain: the shell exits with the code");

	// The game's output and errors do not reach fd 6
	Result noisy = run("sh -c 'echo 12; echo 34 >&2; exit 0'");
	check(noisy.code == 0, "noisy: the game's output does not reach the pipe");

	// Without an open fd 6 (commands of es_systems.cfg): the shell runs as before
	GameEndPipe unused;
	const pid_t pid = fork();
	if (pid == 0)
	{
		const int null = open("/dev/null", O_WRONLY);
		dup2(null, 3);
		dup2(null, 4);
		close(GameEndPipe::FD);
		execl("/bin/sh", "sh", "-c", gameShellLine("sh -c 'exit 7'").c_str(), static_cast<char*>(nullptr));
		_exit(127);
	}
	int status = 0;
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 7, "no fd 6: the shell exits with the code");
	check(!unused.poll(), "no fd 6: nothing is read");

	if (failures == 0)
		std::printf("game end tests passed\n");
	return failures == 0 ? 0 : 1;
}
