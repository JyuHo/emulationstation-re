// Runs a program without a shell, for the arguments that hold a name of the player.
#include "ApiSystem.h"

#include "Log.h"
#include "utils/StringUtil.h"

#include <cerrno>
#include <cstdio>
#include <cstring>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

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
