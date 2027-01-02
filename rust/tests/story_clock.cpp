#include "story_clock.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <ctime>
#include <dlfcn.h>
#include <poll.h>
#include <pthread.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace
{
	constexpr int64_t SECOND = 1'000'000'000;

	std::atomic<int64_t> jumped{ 0 };

	int64_t number(const timespec& time)
	{
		return time.tv_sec * SECOND + time.tv_nsec;
	}

	timespec toTime(int64_t nanoseconds)
	{
		const int64_t positive = std::max<int64_t>(nanoseconds, 0);
		return { positive / SECOND, positive % SECOND };
	}

	int64_t realNow(clockid_t clock)
	{
		timespec now{};
		syscall(SYS_clock_gettime, clock, &now);
		return number(now);
	}

	int64_t start()
	{
		static const int64_t first = realNow(CLOCK_MONOTONIC);
		return first;
	}

	bool isFaster(clockid_t clock)
	{
		return clock == CLOCK_MONOTONIC || clock == CLOCK_MONOTONIC_RAW || clock == CLOCK_MONOTONIC_COARSE || clock == CLOCK_BOOTTIME;
	}

	// When a time of the story comes, for the system
	timespec toReal(const timespec& time)
	{
		return toTime(start() + (number(time) - jumped - start()) / StoryClock::SPEED);
	}

	int faster(int milliseconds)
	{
		return milliseconds <= 0 ? milliseconds : std::max(1, milliseconds / StoryClock::SPEED);
	}

	template <typename Function>
	Function* next(const char* name)
	{
		return reinterpret_cast<Function*>(dlsym(RTLD_NEXT, name));
	}
}   // namespace

void StoryClock::jump(int seconds)
{
	jumped += seconds * SECOND;
}

// All what waits in ES and in libcurl goes through these
extern "C" int clock_gettime(clockid_t clock, timespec* time) noexcept
{
	if (!isFaster(clock))
		return static_cast<int>(syscall(SYS_clock_gettime, clock, time));
	const int64_t first = start();
	*time = toTime(first + (realNow(CLOCK_MONOTONIC) - first) * StoryClock::SPEED + jumped);
	return 0;
}

extern "C" int clock_nanosleep(clockid_t clock, int flags, const timespec* time, timespec* left)
{
	timespec wait = *time;
	if (isFaster(clock))
		wait = (flags & TIMER_ABSTIME) != 0 ? toReal(*time) : toTime(number(*time) / StoryClock::SPEED);
	return syscall(SYS_clock_nanosleep, clock, flags, &wait, left) == 0 ? 0 : errno;
}

extern "C" int nanosleep(const timespec* time, timespec* left)
{
	const timespec wait = toTime(number(*time) / StoryClock::SPEED);
	return static_cast<int>(syscall(SYS_nanosleep, &wait, left));
}

extern "C" int poll(pollfd* ways, nfds_t count, int milliseconds)
{
	static auto* const real = next<int(pollfd*, nfds_t, int)>("poll");
	return real(ways, count, faster(milliseconds));
}

extern "C" int pthread_cond_clockwait(pthread_cond_t* condition, pthread_mutex_t* mutex, clockid_t clock, const timespec* time)
{
	static auto* const real = next<int(pthread_cond_t*, pthread_mutex_t*, clockid_t, const timespec*)>("pthread_cond_clockwait");
	const timespec end = isFaster(clock) ? toReal(*time) : *time;
	return real(condition, mutex, clock, &end);
}
