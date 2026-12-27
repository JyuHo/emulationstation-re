// The commands of the menus: with a shell, or without one when a name of the player is in the command.
#include "ApiSystem.h"

#include "Log.h"
#include "utils/StringUtil.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::vector<std::string> ApiSystem::executeEnumerationScript(const std::string command)
{
	LOG(LogDebug) << "ApiSystem::executeEnumerationScript -> " << command;

	std::vector<std::string> res;

	// NOLINTNEXTLINE(bugprone-command-processor)
	FILE* pipe = popen(command.c_str(), "r");

	if (pipe == nullptr)
		return res;

	char line[1024];
	while (fgets(line, 1024, pipe))
	{
		strtok(line, "\n");
		res.push_back(std::string(line));
	}

	pclose(pipe);
	return res;
}

std::vector<std::string> ApiSystem::executeEnumerationCommand(const std::vector<std::string>& args)
{
	LOG(LogDebug) << "ApiSystem::executeEnumerationCommand -> " << Utils::String::join(args, " ");

	std::vector<std::string> res;
	if (args.empty())
		return res;

	// argv is built before fork(): the child of a threaded process should not allocate
	std::vector<char*> argv;
	for (const auto& arg : args)
		argv.push_back(const_cast<char*>(arg.c_str()));
	argv.push_back(nullptr);

	int fds[2];
	if (pipe2(fds, O_CLOEXEC) != 0)
		return res;

	pid_t pid = fork();
	if (pid == 0)
	{
		dup2(fds[1], STDOUT_FILENO);
		execvp(argv[0], argv.data());
		_exit(127);
	}

	close(fds[1]);
	if (pid < 0)
	{
		close(fds[0]);
		return res;
	}

	FILE* output = fdopen(fds[0], "r");
	if (output == nullptr)
		close(fds[0]);
	else
	{
		char line[1024];
		while (fgets(line, 1024, output))
		{
			strtok(line, "\n");
			res.push_back(std::string(line));
		}
		fclose(output);
	}

	while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR)
		;

	return res;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::pair<std::string, int> ApiSystem::executeScript(const std::string command, const std::function<void(const std::string)>& func)
{
	LOG(LogInfo) << "ApiSystem::executeScript -> " << command;

	// NOLINTNEXTLINE(bugprone-command-processor)
	FILE* pipe = popen(command.c_str(), "r");
	if (pipe == nullptr)
	{
		LOG(LogError) << "Error executing " << command;
		return std::pair<std::string, int>("Error starting command : " + command, -1);
	}

	char line[1024];
	while (fgets(line, 1024, pipe))
	{
		strtok(line, "\n");

		if (func != nullptr)
			func(std::string(line));
	}

	int exitCode = WEXITSTATUS(pclose(pipe));
	return std::pair<std::string, int>(line, exitCode);
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool ApiSystem::executeScript(const std::string command)
{
	LOG(LogInfo) << "Running " << command;

	// NOLINTNEXTLINE(bugprone-command-processor)
	if (system(command.c_str()) == 0)
		return true;

	LOG(LogError) << "Error executing " << command;
	return false;
}
