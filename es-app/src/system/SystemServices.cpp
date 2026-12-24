// Desktop services: the helpers that run a system command without a shell and read its output,
// shared by the Wi-Fi, Bluetooth, time zone and audio files. A command is only started from $PATH,
// with its stderr dropped, and its exit code decides the result.
#include "system/SystemServices.h"
#include "system/SystemServicesInternal.h"

#include "Log.h"
#include "utils/StringUtil.h"

#include <cstdlib>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace SystemServices
{
	namespace Detail
	{
		// Starts argv[0] from $PATH with stdout on a pipe (or /dev/null when outFd is null)
		pid_t spawn(const std::vector<std::string>& argv, int* outFd)
		{
			int fds[2] = { -1, -1 };
			if (outFd != nullptr && pipe(fds) != 0)
				return -1;

			pid_t pid = fork();
			if (pid < 0)
			{
				if (outFd != nullptr) { close(fds[0]); close(fds[1]); }
				return -1;
			}

			if (pid == 0)
			{
				int devNull = open("/dev/null", O_RDWR);
				if (devNull < 0)
					_exit(127);
				dup2(devNull, STDIN_FILENO);
				dup2(outFd != nullptr ? fds[1] : devNull, STDOUT_FILENO);
				dup2(devNull, STDERR_FILENO);
				if (outFd != nullptr) { close(fds[0]); close(fds[1]); }
				close(devNull);

				std::vector<char*> args;
				for (auto& a : argv)
					args.push_back(const_cast<char*>(a.c_str()));
				args.push_back(nullptr);

				execvp(args[0], args.data());
				_exit(127);
			}

			if (outFd != nullptr)
			{
				close(fds[1]);
				*outFd = fds[0];
			}
			return pid;
		}

		int waitFor(pid_t pid)
		{
			int status = 0;
			if (waitpid(pid, &status, 0) < 0)
				return -1;
			return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
		}
	}   // namespace Detail

	bool hasCommand(const std::string& name)
	{
		const char* path = getenv("PATH");
		for (const auto& dir : Utils::String::split(path != nullptr ? path : "/usr/local/bin:/usr/bin:/bin", ':'))
		{
			if (dir.empty())
				continue;

			std::string candidate = dir + "/" + name;
			struct stat st;
			if (stat(candidate.c_str(), &st) == 0 && S_ISREG(st.st_mode) && access(candidate.c_str(), X_OK) == 0)
				return true;
		}
		return false;
	}

	int run(const std::vector<std::string>& argv, std::string* output)
	{
		if (argv.empty())
			return -1;

		LOG(LogDebug) << "SystemServices: " << argv[0] << (argv.size() > 1 ? " " + argv[1] : "");

		int fd = -1;
		pid_t pid = Detail::spawn(argv, output != nullptr ? &fd : nullptr);
		if (pid < 0)
			return -1;

		if (output != nullptr)
		{
			output->clear();
			char buffer[4096];
			ssize_t n;
			while ((n = read(fd, buffer, sizeof(buffer))) > 0)
				output->append(buffer, n);
			close(fd);
		}

		int code = Detail::waitFor(pid);
		if (code != 0)
			LOG(LogWarning) << "SystemServices: " << argv[0] << " exited with " << code;
		return code;
	}
}
