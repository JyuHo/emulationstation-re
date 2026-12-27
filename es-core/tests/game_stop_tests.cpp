// Unit tests for the end of a game that ES closes. Built with -DES_TESTS=ON, run with ctest.
// The game is this program itself, started with --game through the real shell line. It must get
// SIGTERM once, have the time to save, and be killed only when it ignores the request.

#include "utils/PlatformGameEnd.h"
#include "utils/PlatformGameStop.h"
#include "utils/PlatformProcessTree.h"

#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "Log.h"

using namespace Utils::Platform;
using Clock = std::chrono::steady_clock;

LogLevel Log::mReportingLevel = LogError;
bool Log::mEnabled = false;
Log::Log(LogLevel level)
    : mLevel(level)
{
}
Log::~Log() = default;
std::ostringstream& Log::stream()
{
	static std::ostringstream unused;
	return unused;
}

static int failures = 0;

static void check(bool ok, const char* what)
{
	if (!ok)
	{
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

static volatile sig_atomic_t requests = 0;

static void countRequest(int /*signal*/)
{
	requests = requests + 1;
}

// The game: says it is ready, then saves the number of requests saveMs after the first one
static int playGame(const std::string& file, int saveMs)
{
	signal(SIGTERM, countRequest);
	std::ofstream(file + ".ready") << "ready";
	while (requests == 0)
		usleep(1000);
	for (int waited = 0; waited < saveMs; waited += 10)
		usleep(10 * 1000);
	std::ofstream(file) << requests;
	return 0;
}

struct Result
{
	std::string saved;   // what the game wrote: empty when it was killed before
	long ms = 0;         // from the request to the end
};

static void waitFor(const std::string& file)
{
	for (int i = 0; i < 500 && !std::filesystem::exists(file); ++i)
		usleep(10 * 1000);
}

// Runs command as runStoppable does, and closes it once the game is ready
static Result close(const std::string& command, const std::string& file)
{
	const pid_t pid = fork();
	if (pid == 0)
	{
		setpgid(0, 0);
		const int null = open("/dev/null", O_WRONLY);
		dup2(null, 3);
		dup2(null, 4);
		dup2(null, GameEndPipe::FD);
		execl("/bin/sh", "sh", "-c", gameShellLine(command).c_str(), static_cast<char*>(nullptr));
		_exit(127);
	}
	setpgid(pid, pid);
	waitFor(file + ".ready");

	GameStop stop(pid, file, "");
	check(!stop.isRequested(), "nothing is asked at first");
	const auto start = Clock::now();
	stop.request();
	check(stop.isRequested(), "the request is kept");
	while (waitpid(pid, nullptr, WNOHANG) == 0)
	{
		stop.follow();
		usleep(20 * 1000);
	}
	stop.finish();

	Result result;
	result.ms = static_cast<long>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count());
	std::ifstream(file) >> result.saved;
	return result;
}

// Looks for processes while others start and end: reading one that ends must not throw
static void testProcessesThatEnd()
{
	const pid_t pid = fork();
	if (pid == 0)
	{
		setpgid(0, 0);
		execl("/bin/sh", "sh", "-c", "while :; do /bin/true; done", static_cast<char*>(nullptr));
		_exit(127);
	}
	const auto end = Clock::now() + std::chrono::seconds(2);
	while (Clock::now() < end)
	{
		std::vector<pid_t> found;
		addMatchingProcesses(found, "no process has this text 5f1d", "nor this one");
	}
	check(isProcessRunning(pid), "a process that runs");
	kill(-pid, SIGKILL);
	usleep(100 * 1000);
	check(!isProcessRunning(pid), "a process that ended is not running, even before waitpid");
	waitpid(pid, nullptr, 0);
	check(!isProcessRunning(pid), "a process that is gone is not running");
}

int main(int argc, char** argv)
{
	if (argc == 4 && std::string(argv[1]) == "--game")
		return playGame(argv[2], std::atoi(argv[3]));

	const auto folder = std::filesystem::temp_directory_path() / ("es-game-stop-" + std::to_string(getpid()));
	std::filesystem::create_directories(folder);
	const std::string self = std::filesystem::read_symlink("/proc/self/exe").string();
	auto game = [&](const char* name, int saveMs)
	{ return "'" + self + "' --game " + (folder / name).string() + " " + std::to_string(saveMs); };
	auto file = [&](const char* name)
	{ return (folder / name).string(); };

	const Result plain = close(game("plain", 700), file("plain"));
	check(plain.saved == "1", "plain: the game saves, and is asked once");
	check(plain.ms >= 700 && plain.ms < 2000, "plain: ES returns once the game has saved");

	const Result script = close("sh -c '" + std::string("\"$0\" --game \"$1\" 700; sleep 30' '") + self + "' " + file("script"), file("script"));
	check(script.saved == "1", "script: the game saves, and is asked once");
	check(script.ms < 2000, "script: what the script does next is not waited for");

	const Result escaped = close("setsid -f " + game("escaped", 700) + " >/dev/null", file("escaped"));
	check(escaped.saved == "1", "escaped: a game out of the shell saves too");

	const Result stuck = close(game("stuck", 60000), file("stuck"));
	check(stuck.saved.empty(), "stuck: the game is killed");
	check(stuck.ms >= 4900 && stuck.ms < 6500, "stuck: after five seconds");

	testProcessesThatEnd();

	std::filesystem::remove_all(folder);
	if (failures == 0)
		std::printf("game stop tests passed\n");
	return failures == 0 ? 0 : 1;
}
