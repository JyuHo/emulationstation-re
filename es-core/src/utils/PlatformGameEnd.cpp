// The game's exit code, read by ES from a pipe while the shell that runs the game may still be
// waiting for processes the game left behind. See PlatformGameEnd.h.
#include "utils/PlatformGameEnd.h"

#include <fcntl.h>
#include <unistd.h>

#include <cstdlib>

namespace Utils
{
	namespace Platform
	{
		std::string gameShellLine(const std::string& command)
		{
			// From the inside out: the command writes its errors to the stderr log and gets none of
			// the extra descriptors; its exit code goes to fd 6 at once, and to fd 5 while head
			// keeps the first 300 lines of its output for the stdout log. The outer read takes the
			// code back from fd 5 and exits with it, so the pipeline returns the command's own exit
			// code, not head's. The shell itself only exits once every writer of the output pipe
			// is gone, processes the command left included: fd 6 tells ES earlier.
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
	}   // namespace Platform
}   // namespace Utils
