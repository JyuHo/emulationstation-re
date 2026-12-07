// Process helpers of the control center: the capture tool is looked up in $PATH and started
// without a shell, so a path with spaces stays one argument, and the caller waits for its file.
#include "ControlCenterInternal.h"

#include "utils/FileSystemUtil.h"

#include <SDL3/SDL.h>

#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <string>
#include <vector>

extern char** environ;

namespace ControlCenterDetail
{
	bool commandExists(const char* command)
	{
		const char* path = std::getenv("PATH");
		if (path == nullptr)
			return false;

		const std::string dirs(path);
		size_t start = 0;
		while (start <= dirs.size())
		{
			const size_t end = dirs.find(':', start);
			std::string dir = dirs.substr(start, end == std::string::npos ? std::string::npos : end - start);
			if (dir.empty())
				dir = ".";

			if (access((dir + "/" + command).c_str(), X_OK) == 0)
				return true;

			if (end == std::string::npos)
				break;

			start = end + 1;
		}

		return false;
	}

	bool waitForFile(const std::string& path, int milliseconds)
	{
		for (int waited = 0; waited < milliseconds; waited += 100)
		{
			if (Utils::FileSystem::exists(path))
				return true;
			SDL_Delay(100);
		}

		return Utils::FileSystem::exists(path);
	}

	// Runs a program without a shell: paths and environment values are single argv
	// entries, never reinterpreted by /bin/sh.
	// A program is started directly, with its arguments as separate entries: a path or a display
	// name with spaces can never be reinterpreted by a shell.
	bool runProcess(const std::vector<std::string>& args)
	{
		if (args.empty())
			return false;

		std::vector<char*> argv;
		argv.reserve(args.size() + 1);
		for (const std::string& arg : args)
			argv.push_back(const_cast<char*>(arg.c_str()));
		argv.push_back(nullptr);

		pid_t pid = 0;
		if (posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ) != 0)
			return false;

		int status = 0;
		while (waitpid(pid, &status, 0) < 0)
		{
			if (errno != EINTR)
				return false;
		}

		return WIFEXITED(status) && WEXITSTATUS(status) == 0;
	}
}   // namespace ControlCenterDetail
