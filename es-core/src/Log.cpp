#include "Log.h"

#include "utils/FileSystemUtil.h"
#include "utils/Platform.h"
#include "Settings.h"
#include "Paths.h"

#include <iostream>
#include <mutex>
#include <SDL3/SDL_thread.h>
#include <SDL3/SDL_timer.h>
#include <iomanip>
#include <fstream>
#include <iomanip>
#include <csignal>

#include <thread>
#include <condition_variable>

#if defined(__linux__)
#include <unistd.h>
#endif

LogLevel Log::mReportingLevel = (LogLevel)-1;
bool Log::mEnabled = false;

static thread_local std::ostringstream tl_stream;

// Background log writer. Producers append to a buffer under mMutex and the
// worker swaps buffers so disk I/O never holds the lock. Errors (and debug
// builds) are mirrored to stderr, and the file is flushed every few batches.
// Only the worker touches the stream; flush requests are handled by it.
class AsyncLogger
{
  public:
	static AsyncLogger& instance()
	{
		static AsyncLogger inst;
		return inst;
	}

	struct Entry
	{
		LogLevel level;
		std::string msg;
	};

	void open(const std::string& path, LogLevel level, bool debugToStderr)
	{
		mFile.open(path, std::ios::out | std::ios::trunc);
		if (!mFile.is_open())
		{
			std::cerr << "[Log] Cannot open: " << path << "\n";
			return;
		}

		mBufA.reserve(256);
		mBufB.reserve(256);

		mLevel.store(level, std::memory_order_relaxed);
		mDebugToStderr = debugToStderr;
		mShutdown = false;
		mEnabled.store(true, std::memory_order_release);
		mThread = std::thread(&AsyncLogger::workerLoop, this);
	}

	void close()
	{
		if (!mEnabled.load(std::memory_order_acquire))
			return;

		mEnabled.store(false, std::memory_order_release);
		{
			std::lock_guard<std::mutex> lk(mMutex);
			mShutdown = true;
		}

		mCV.notify_one();

		if (mThread.joinable())
			mThread.join();

		drainBuffer();
		mFile.flush();
		mFile.close();
	}

	void emergencyFlush()
	{
		if (!mEnabled.load(std::memory_order_acquire))
			return;

		mEmergency.store(true, std::memory_order_release);
		mCV.notify_one();

		for (int i = 0; i < 200 && mEmergency.load(std::memory_order_acquire); ++i)
			std::this_thread::sleep_for(std::chrono::microseconds(50));
	}

	void enqueue(LogLevel level, std::string&& msg)
	{
		{
			std::lock_guard<std::mutex> lk(mMutex);
			mWriteBuf->push_back({ level, std::move(msg) });
		}
		mCV.notify_one();
	}

	void setLevel(LogLevel l)
	{
		mLevel.store(l, std::memory_order_relaxed);
	}
	LogLevel getLevel() const
	{
		return mLevel.load(std::memory_order_relaxed);
	}
	bool isEnabled() const
	{
		return mEnabled.load(std::memory_order_relaxed);
	}

  private:
	AsyncLogger()
	    : mWriteBuf(&mBufA), mDrainBuf(&mBufB) {}

	void workerLoop()
	{
		while (true)
		{
			{
				std::unique_lock<std::mutex> lk(mMutex);
				mCV.wait(lk, [this]
				    { return !mWriteBuf->empty() || mShutdown || mEmergency.load(std::memory_order_acquire); });

				std::swap(mWriteBuf, mDrainBuf);
			}

			drainBuffer();

			if (mEmergency.load(std::memory_order_acquire))
			{
				mFile.flush();
				mEmergency.store(false, std::memory_order_release);
			}

			if (++mBatchCount % kFsyncEveryNBatches == 0)
				mFile.flush();

			if (mShutdown)
				break;
		}
	}

	void drainBuffer()
	{
		for (const auto& e : *mDrainBuf)
			writeLine(e);

		mDrainBuf->clear();
	}

	void writeLine(const Entry& e)
	{
		mFile << e.msg << '\n';

		if (e.level == LogError || mDebugToStderr)
		{
			std::cerr << e.msg << '\n';
		}
	}

	static const char* levelTag(LogLevel l)
	{
		switch (l)
		{
		case LogError:
			return "ERROR";
		case LogWarning:
			return "WARNING";
		case LogDebug:
			return "DEBUG";
		default:
			return "INFO";
		}
	}

	std::ofstream mFile;
	std::thread mThread;

	// Double buffer
	std::vector<Entry> mBufA, mBufB;
	std::vector<Entry>* mWriteBuf;
	std::vector<Entry>* mDrainBuf;

	std::mutex mMutex;
	std::condition_variable mCV;
	bool mShutdown{ false };
	bool mDebugToStderr{ false };

	std::atomic<LogLevel> mLevel{ LogInfo };
	std::atomic<bool> mEnabled{ false };
	std::atomic<bool> mEmergency{ false };

	uint32_t mBatchCount{ 0 };

	static constexpr uint32_t kFsyncEveryNBatches = 8;
};

static inline uint64_t getOsThreadId()
{
#if defined(__linux__)
	return static_cast<uint64_t>(::gettid());
#else
	return SDL_GetCurrentThreadID();
#endif
}

std::ostringstream& Log::stream()
{
	auto now = std::chrono::system_clock::now();
	auto tt = std::chrono::system_clock::to_time_t(now);
	struct tm tm_buf{};
	localtime_r(&tt, &tm_buf);
	tl_stream << std::put_time(&tm_buf, "%F %T") << '\t';

	tl_stream << "[" << std::to_string(getOsThreadId()) << "]\t";

	switch (mLevel)
	{
	case LogError:
		tl_stream << "ERROR\t";
		break;
	case LogWarning:
		tl_stream << "WARNING\t";
		break;
	case LogDebug:
		tl_stream << "DEBUG\t";
		break;
	default:
		tl_stream << "INFO\t";
		break;
	}
	return tl_stream;
}

Log::Log(LogLevel level) : mLevel(level)
{
	tl_stream.str("");
	tl_stream.clear();
}

static void crashHandler(int sig)
{
	// A signal handler may only call async-signal-safe functions: no mutex,
	// condition variable or stream. Flushing the log is left to the worker.
	signal(sig, SIG_DFL);
	raise(sig);
}

void Log::init()
{
	AsyncLogger::instance().close();

	LogLevel lvl = LogInfo;
	if (Settings::getInstance()->getBool("Debug"))
	{
		lvl = LogDebug;
	}
	else
	{
		auto level = Settings::getInstance()->getString("LogLevel");
		if (level == "debug")
			lvl = LogDebug;
		else if (level == "information")
			lvl = LogInfo;
		else if (level == "warning")
			lvl = LogWarning;
		else if (level == "error")
			lvl = LogError;
		else if (level.empty())
			lvl = LogError;
		else
			lvl = (LogLevel)-1;   // disabled
	}

	// signal(SIGSEGV, crashHandler); // It's already managed by main()
	signal(SIGABRT, crashHandler);

	// Before the disabled-log return, else SDL takes SIGTERM and ES ignores it
	signal(SIGTERM, crashHandler);

	// Rotate es_log.txt through es_log.0.txt .. es_log.3.txt so the current
	// run is always the plain file and the four previous runs stay available.
	auto base = Paths::getLogPath() + "/es_log";
	auto logPath = base + ".txt";

	if ((int)lvl < 0)
	{
		Utils::FileSystem::removeFile(logPath);
		mEnabled = false;
		return;
	}

	static constexpr int kMaxArchives = 4;   // Keep 5 logs ( current + 4 latest )

	Utils::FileSystem::removeFile(base + "." + std::to_string(kMaxArchives - 1) + ".txt");

	for (int i = kMaxArchives - 2; i >= 0; --i)
	{
		Utils::FileSystem::renameFile(
		    base + "." + std::to_string(i) + ".txt",
		    base + "." + std::to_string(i + 1) + ".txt", true);
	}

	Utils::FileSystem::renameFile(logPath, base + ".0.txt", true);

	bool debugToStderr = (lvl >= LogDebug);
	AsyncLogger::instance().open(logPath, lvl, debugToStderr);

	mReportingLevel = lvl;
	mEnabled = true;
}

void Log::flush()
{
	AsyncLogger::instance().emergencyFlush();
}

void Log::close()
{
	mEnabled = false;
	AsyncLogger::instance().close();
}

Log::~Log()
{
	AsyncLogger::instance().enqueue(mLevel, tl_stream.str());
}

StopWatch::StopWatch(const std::string& elapsedMillisecondsMessage, LogLevel level)
{
	mMessage = elapsedMillisecondsMessage;
	mLevel = level;
	mStartTicks = SDL_GetTicks();
}

StopWatch::~StopWatch()
{
	int elapsed = SDL_GetTicks() - mStartTicks;
	LOG(mLevel) << mMessage << " " << elapsed << "ms";
}
