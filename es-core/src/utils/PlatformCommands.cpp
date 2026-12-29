#include "Platform.h"

#include <fstream>
#include <string>

#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "Paths.h"
#include "Scripting.h"
#include "utils/PlatformPower.h"

#include <SDL3/SDL_events.h>

namespace Utils
{
	namespace Platform
	{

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

		static void touch(const std::string& filename)
		{
			const std::ofstream file(filename, std::ios::app);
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

			startAgain(argv);
		}

		bool isFastShutdown()
		{
			return quitMode == QuitMode::FAST_REBOOT || quitMode == QuitMode::FAST_SHUTDOWN;
		}

	}   // namespace Platform
}   // namespace Utils
