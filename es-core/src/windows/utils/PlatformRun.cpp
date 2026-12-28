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
		using GamePointer = std::unique_ptr<EsGame, decltype(&es_game_free)>;

		static std::string logFile(const std::string& name)
		{
			return Log::enabled() ? Utils::FileSystem::combine(Paths::getLogPath(), name) : "";
		}

		static GamePointer start(const ProcessStartInfo& process)
		{
			const std::string output = logFile(process.stdoutFilename);
			const std::string errors = logFile(process.stderrFilename);
			std::string reason;
			GamePointer game(es_game_start(view(process.command), view(output), view(errors), !process.endWithGame, &reason, RustText::append), es_game_free);
			if (game == nullptr)
				LOG(LogError) << "Cannot start " << process.command << ": " << reason;
			return game;
		}

		// Until the game is over. False when ES closed it
		static bool follow(const ProcessStartInfo& process, EsGame* game)
		{
			while (!es_game_wait(game, 50))
			{
				// Windows would say that ES does not answer, and the game waits for ES when it changes the screen
				SDL_PumpEvents();

				if (process.tick)
					process.tick();
				if (process.stopRequested && process.stopRequested())
				{
					LOG(LogInfo) << "Closing the emulator";
					es_game_close(game);
					while (!es_game_wait(game, 50))
						SDL_PumpEvents();
					return false;
				}
			}
			return true;
		}

		int ProcessStartInfo::run() const
		{
			if (command.empty())
				return 1;
			if (window != nullptr)
				window->renderSplashScreen();

			const GamePointer game = start(*this);
			if (game == nullptr)
				return 1;
			if (!waitForExit)
				return 0;

			pauseProcess = [&game](bool paused)
			{ es_game_pause(game.get(), paused); };
			const bool endedByItself = follow(*this, game.get());
			pauseProcess = nullptr;

			// closed on purpose: not an error for the player
			return endedByItself ? es_game_code(game.get()) : 0;
		}
	}   // namespace Platform
}   // namespace Utils
