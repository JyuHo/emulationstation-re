#pragma once
#ifndef ES_CORE_UTILS_PLATFORM_GAME_END_H
#define ES_CORE_UTILS_PLATFORM_GAME_END_H

#include <chrono>
#include <optional>
#include <string>

namespace Utils
{
	namespace Platform
	{
		// The shell that runs a game writes the game's exit code on file descriptor 6 as soon as
		// the game itself exits. A process the game leaves behind (an AppImage's FUSE daemon, a
		// helper) can keep the shell waiting on the game's output pipe: with the code in hand,
		// ES knows the game is over and does not wait for it.
		// The shell line that runs command with ES's descriptors: 3 is the stdout log and 4 the
		// stderr log, 6 the GameEndPipe (when open). The line exits with the command's own code.
		std::string gameShellLine(const std::string& command);

		class GameEndPipe
		{
		  public:
			GameEndPipe();
			~GameEndPipe();

			GameEndPipe(const GameEndPipe&) = delete;
			GameEndPipe& operator=(const GameEndPipe&) = delete;

			static constexpr int FD = 6;

			// In the child, after fork(): puts the write end at FD (only async-signal-safe calls)
			void install() const;
			// In the parent, after fork(): only the child writes
			void closeWriteEnd();

			// The game's exit code, once the shell has written it
			std::optional<int> poll();
			// When poll() first saw the code
			std::chrono::steady_clock::time_point endedAt() const
			{
				return mEndedAt;
			}

		  private:
			int mRead = -1;
			int mWrite = -1;
			std::string mBuffer;
			std::optional<int> mCode;
			std::chrono::steady_clock::time_point mEndedAt;
		};
	}   // namespace Platform
}   // namespace Utils

#endif   // ES_CORE_UTILS_PLATFORM_GAME_END_H
