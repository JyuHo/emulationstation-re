#include "Log.h"

#include "utils/FileSystemUtil.h"
#include "utils/Platform.h"
#include "utils/RustText.h"
#include "es_rust_core_socle.h"
#include "Settings.h"
#include "Paths.h"

#include <iostream>
#include <mutex>
#include <SDL3/SDL_thread.h>
#include <SDL3/SDL_timer.h>
#include <fstream>
#include <csignal>

#include <thread>
#include <condition_variable>

#if defined(__linux__)
#include <unistd.h>
#endif

using Utils::RustText::append;
using Utils::RustText::view;

LogLevel Log::mReportingLevel = (LogLevel)-1;
bool Log::mEnabled = false;

static thread_local std::ostringstream tl_stream;

// Background log writer. Producers append to the queue of es-utils/src/core_log.rs and the worker
// swaps its buffers so disk I/O never holds the lock. Errors (and debug builds) are mirrored to
// stderr, and the file is flushed every few batches. The thread, the mutex, the condition variable,
// the file and the signals stay here.
class AsyncLogger
{
  public:
	static AsyncLogger& instance()
	{
		static AsyncLogger inst;
		return inst;
	}

	void open(const std::string& path, LogLevel level, bool debugToStderr)
	{
		mFile.open(path, std::ios::out | std::ios::trunc);
		if (!mFile.is_open())
		{
			std::cerr << "[Log] Cannot open: " << path << "\n";
			return;
		}

		es_core_log_state_open(mState, static_cast<int32_t>(level), debugToStderr);
		mThread = std::thread(&AsyncLogger::workerLoop, this);
	}

	void close()
	{
		if (!es_core_log_state_disable(mState))
			return;

		{
			std::lock_guard<std::mutex> lk(mMutex);
			es_core_log_state_set_shutdown(mState, true);
		}

		mCV.notify_one();

		if (mThread.joinable())
			mThread.join();

		mFile.flush();
		mFile.close();
	}

	void emergencyFlush()
	{
		if (!es_core_log_state_is_enabled(mState))
			return;

		es_core_log_state_set_emergency(mState, true);
		mCV.notify_one();

		for (int i = 0; i < 200 && es_core_log_state_emergency(mState); ++i)
			std::this_thread::sleep_for(std::chrono::microseconds(50));
	}

	void enqueue(LogLevel level, std::string&& msg)
	{
		{
			std::lock_guard<std::mutex> lk(mMutex);
			es_core_log_state_enqueue(mState, static_cast<int32_t>(level), reinterpret_cast<const uint8_t*>(msg.data()), msg.size());
		}
		mCV.notify_one();
	}

  private:
	AsyncLogger()
	    : mState(es_core_log_state_new()) {}

	~AsyncLogger()
	{
		if (!mThread.joinable())
			es_core_log_state_free(mState);
	}

	void workerLoop()
	{
		while (true)
		{
			EsCoreLogBatch* batch = nullptr;
			{
				std::unique_lock<std::mutex> lk(mMutex);
				mCV.wait(lk, [this]
				    { return es_core_log_state_needs_work(mState); });

				batch = es_core_log_state_take_batch(mState);
			}

			const size_t count = es_core_log_batch_count(batch);
			for (size_t index = 0; index < count; ++index)
			{
				size_t length = 0;
				bool toStderr = false;
				const uint8_t* text = es_core_log_batch_line(batch, index, &length, &toStderr);
				if (text == nullptr)
					continue;

				mFile.write(reinterpret_cast<const char*>(text), static_cast<std::streamsize>(length));
				mFile.put('\n');

				if (toStderr)
				{
					std::cerr.write(reinterpret_cast<const char*>(text), static_cast<std::streamsize>(length));
					std::cerr.put('\n');
				}
			}
			es_core_log_batch_free(batch);

			if (es_core_log_state_take_emergency(mState))
				mFile.flush();

			if (es_core_log_state_count_batch(mState))
				mFile.flush();

			if (es_core_log_state_is_shutdown(mState))
				break;
		}
	}

	std::ofstream mFile;
	std::thread mThread;
	EsCoreLogState* mState;

	std::mutex mMutex;
	std::condition_variable mCV;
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

	const EsCoreLogDateTime time = { static_cast<int32_t>(tm_buf.tm_year + 1900), static_cast<int32_t>(tm_buf.tm_mon + 1), static_cast<int32_t>(tm_buf.tm_mday),
		static_cast<int32_t>(tm_buf.tm_hour), static_cast<int32_t>(tm_buf.tm_min), static_cast<int32_t>(tm_buf.tm_sec) };
	std::string prefix;
	es_core_log_prefix(time, getOsThreadId(), static_cast<int32_t>(mLevel), &prefix, append);
	tl_stream << prefix;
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

	Settings* settings = Settings::getInstance();
	const bool debug = settings->getBool("Debug");
	std::string levelSetting;
	if (!debug)
		levelSetting = settings->getString("LogLevel");
	const int32_t level = es_core_log_level(debug, view(levelSetting));
	const LogLevel lvl = static_cast<LogLevel>(level);

	// signal(SIGSEGV, crashHandler); // It's already managed by main()
	signal(SIGABRT, crashHandler);

	// Before the disabled-log return, else SDL takes SIGTERM and ES ignores it
	signal(SIGTERM, crashHandler);

	// Rotate es_log.txt through es_log.0.txt .. es_log.3.txt so the current
	// run is always the plain file and the four previous runs stay available.
	static constexpr size_t kMaxArchives = 4;   // Keep 5 logs ( current + 4 latest )

	EsCoreLogRotation* plan = es_core_log_rotation_new(view(Paths::getLogPath()), kMaxArchives);
	std::string logPath;
	es_core_log_rotation_log_path(plan, &logPath, append);

	if (level < 0)
	{
		Utils::FileSystem::removeFile(logPath);
		es_core_log_rotation_free(plan);
		mEnabled = false;
		return;
	}

	std::string removePath;
	es_core_log_rotation_remove_path(plan, &removePath, append);
	Utils::FileSystem::removeFile(removePath);

	const size_t renameCount = es_core_log_rotation_rename_count(plan);
	for (size_t index = 0; index < renameCount; ++index)
	{
		std::string from;
		std::string to;
		es_core_log_rotation_rename(plan, index, &from, append, &to, append);
		Utils::FileSystem::renameFile(from, to, true);
	}
	es_core_log_rotation_free(plan);

	const bool debugToStderr = (lvl >= LogDebug);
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
	const int elapsed = SDL_GetTicks() - mStartTicks;
	std::string line;
	es_core_log_elapsed(view(mMessage), elapsed, &line, append);
	LOG(mLevel) << line;
}
