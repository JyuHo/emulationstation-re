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
		// stderr log, 6 the GameEndPipe (when open). head keeps the first 300 lines of the output
		// for the log, and the line exits with the command's own code.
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
			// Once the game has been over for grace, ends the shell's own process group (head and
			// the subshells), a single time: true when it did. A process that left the group, such
			// as an AppImage runtime that unmounts its image, finishes its work on its own.
			bool releaseShell(int shellGroup, std::chrono::steady_clock::duration grace);
			bool releasedShell() const;

		  private:
			int mRead = -1;
			int mWrite = -1;
			std::string mBuffer;
			std::optional<int> mCode;
			std::chrono::steady_clock::time_point mEndedAt;
			bool mReleased = false;
		};
	}   // namespace Platform
}   // namespace Utils

#endif   // ES_CORE_UTILS_PLATFORM_GAME_END_H
