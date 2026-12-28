// Windows has no shell to run the lines of ES: Rust reads them, and follows the programs of the game.
#include "utils/Platform.h"

#include "es_rust_windows_game.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "Log.h"
#include "Paths.h"
#include "Window.h"

#include <SDL3/SDL_events.h>

#include <memory>
#include <string>

using Utils::RustText::view;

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

		int ProcessStartInfo::run() const
		{
			if (command.empty())
				return 1;

			if (window != nullptr)
				window->renderSplashScreen();

			std::string output;
			std::string errors;
			if (Log::enabled())
			{
				output = Utils::FileSystem::combine(Paths::getLogPath(), stdoutFilename);
				errors = Utils::FileSystem::combine(Paths::getLogPath(), stderrFilename);
			}

			std::string reason;
			const std::unique_ptr<EsGame, decltype(&es_game_free)> game(
			    es_game_start(view(command), view(output), view(errors), !endWithGame, &reason, RustText::append), es_game_free);
			if (game == nullptr)
			{
				LOG(LogError) << "Cannot start " << command << ": " << reason;
				return 1;
			}
			if (!waitForExit)
				return 0;

			pauseProcess = [&game](bool paused)
			{
				es_game_pause(game.get(), paused);
			};

			bool isClosed = false;
			while (!es_game_wait(game.get(), 50))
			{
				// Windows would say that ES does not answer, and the game waits for ES when it changes the screen
				SDL_PumpEvents();

				if (isClosed)
					continue;
				if (tick)
					tick();
				if (stopRequested && stopRequested())
				{
					LOG(LogInfo) << "Closing the emulator";
					es_game_close(game.get());
					isClosed = true;
				}
			}
			pauseProcess = nullptr;

			// closed on purpose: not an error for the player
			return isClosed ? 0 : es_game_code(game.get());
		}
	}   // namespace Platform
}   // namespace Utils
