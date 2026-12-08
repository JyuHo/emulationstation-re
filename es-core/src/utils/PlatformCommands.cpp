#include "Platform.h"

#include <sys/types.h>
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
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "Paths.h"
#include "Scripting.h"

#include <SDL3/SDL_events.h>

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
			return 0;   // NOLINT
		}

		void touch(const std::string& filename)
		{
			int fd = open(filename.c_str(), O_CREAT | O_WRONLY, 0644);
			if (fd >= 0)
				close(fd);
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

		bool isFastShutdown()
		{
			return quitMode == QuitMode::FAST_REBOOT || quitMode == QuitMode::FAST_SHUTDOWN;
		}

	}   // namespace Platform
}   // namespace Utils
