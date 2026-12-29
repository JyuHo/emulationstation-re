#include "utils/PlatformPower.h"

#include <unistd.h>

#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace Utils
{
	namespace Platform
	{
		int runShutdownCommand()
		{
			return system("systemctl poweroff");   // NOLINT
		}

		int runRestartCommand()
		{
			return system("systemctl reboot");   // NOLINT
		}

		void startAgain(char* argv[])
		{
			// The new instance reopens the log, the controllers, the HTTP port...: none of ours may leak into it
			close_range(3, ~0U, CLOSE_RANGE_CLOEXEC);

			// Start from our path rather than /proc/self/exe: an update may have replaced it.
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
			execv("/proc/self/exe", argv);   // the binary is gone from its path: same version again
			fprintf(stderr, "EmulationStation: restart failed: %s\n", strerror(errno));
		}
	}   // namespace Platform
}   // namespace Utils
