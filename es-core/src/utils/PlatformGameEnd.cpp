// The game's exit code on a pipe of its own: see PlatformGameEnd.h.
#include "utils/PlatformGameEnd.h"

#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

#include <cstdlib>

namespace Utils
{
	namespace Platform
	{
		std::string gameShellLine(const std::string& command)
		{
			// The command gets none of the extra descriptors; its code goes to fd 6 at once, and
			// through fd 5 to the outer read, which exits with it (not with head's code)
			return "((((" + command + " 2>&4 3>&- 4>&- 5>&- 6>&- ; xs=$?; echo $xs 2>/dev/null >&6; echo $xs >&5)" +
			    " | head -300 >&3) 5>&1) | (read xs; exit $xs))";
		}

		GameEndPipe::GameEndPipe()
		{
			int fds[2];
			if (pipe2(fds, O_CLOEXEC) != 0)
				return;
			// Above the descriptors the shell gets (3 to 6), so placing those never overwrites the pipe
			mRead = fcntl(fds[0], F_DUPFD_CLOEXEC, 10);
			mWrite = fcntl(fds[1], F_DUPFD_CLOEXEC, 10);
			close(fds[0]);
			close(fds[1]);
			// read from the 50 ms loop of runStoppable, which must never block
			fcntl(mRead, F_SETFL, fcntl(mRead, F_GETFL) | O_NONBLOCK);
		}

		GameEndPipe::~GameEndPipe()
		{
			closeWriteEnd();
			if (mRead >= 0)
				close(mRead);
		}

		void GameEndPipe::install() const
		{
			// dup2 drops close-on-exec on the copy, so the shell gets it
			if (mWrite >= 0)
				dup2(mWrite, FD);
		}

		void GameEndPipe::closeWriteEnd()
		{
			if (mWrite >= 0)
				close(mWrite);
			mWrite = -1;
		}

		std::optional<int> GameEndPipe::poll()
		{
			if (mCode || mRead < 0)
				return mCode;

			char chunk[32];
			ssize_t count = 0;
			while ((count = read(mRead, chunk, sizeof(chunk))) > 0)
				mBuffer.append(chunk, static_cast<size_t>(count));

			// the shell writes "<code>\n" once
			if (mBuffer.find('\n') != std::string::npos)
			{
				mCode = std::atoi(mBuffer.c_str());
				mEndedAt = std::chrono::steady_clock::now();
			}
			return mCode;
		}

		bool GameEndPipe::releaseShell(int shellGroup, std::chrono::steady_clock::duration grace)
		{
			if (mReleased || !poll() || std::chrono::steady_clock::now() - mEndedAt < grace)
				return false;

			mReleased = true;
			kill(-shellGroup, SIGTERM);
			return true;
		}

		bool GameEndPipe::releasedShell() const
		{
			return mReleased;
		}
	}   // namespace Platform
}   // namespace Utils
