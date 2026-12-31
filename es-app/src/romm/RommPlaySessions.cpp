#include "romm/RommPlaySessions.h"
#include "es_rust.h"
#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommJson.h"

#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/JsonDocument.h"
#include "utils/RustText.h"

#include <atomic>
#include <mutex>
#include <set>
#include <thread>
#include <vector>
#include <algorithm>

namespace Romm
{
	static const size_t MAX_BATCH = 100;   // RomM refuses bigger batches

	static std::mutex sQueueMutex;    // the queue file
	static std::mutex sThreadMutex;   // the sender thread
	static std::thread sThread;
	static std::atomic<bool> sSending(false);
	static std::atomic<bool> sMissingPermission(false);
	static std::atomic<bool> sCancel(false);

	// The file and the request are in Rust: rust/es-utils/src/romm_sessions.rs.
	using Session = EsRommSession;

	std::string RommPlaySessions::getQueuePath()
	{
		return getConfigDirectory() + "/play-sessions.txt";
	}

	static std::vector<Session> readQueue()
	{
		std::vector<Session> sessions;
		std::string path = RommPlaySessions::getQueuePath();
		if (!Utils::FileSystem::exists(path, false))
			return sessions;

		const std::string text = Utils::FileSystem::readAllText(path);
		const auto add = [](void* out, const Session* session) noexcept
		{ static_cast<std::vector<Session>*>(out)->push_back(*session); };
		es_romm_sessions_read(Utils::RustText::view(text), &sessions, add);
		return sessions;
	}

	static void writeQueue(const std::vector<Session>& sessions)
	{
		std::string path = RommPlaySessions::getQueuePath();
		if (sessions.empty())
		{
			Utils::FileSystem::removeFile(path);
			return;
		}

		std::string text;
		es_romm_sessions_write({ sessions.data(), sessions.size() }, false, &text, Utils::RustText::append);
		Utils::FileSystem::createDirectory(getConfigDirectory());
		writeFileAtomic(path, text);
	}

	void RommPlaySessions::record(const std::string& gamePath, time_t start, time_t end)
	{
		RommConfig config = RommConfig::load();
		if (!config.syncPlaySessions || !config.isUsable())
			return;

		int romId = RommCatalog::getRomId(gamePath);
		if (romId <= 0 || end <= start)
			return;   // not a RomM game

		{
			std::unique_lock<std::mutex> lock(sQueueMutex);
			std::vector<Session> sessions = readQueue();
			sessions.push_back(Session{ romId, start, end });
			writeQueue(sessions);
		}

		LOG(LogInfo) << "RomM: play session queued, rom " << romId << ", " << (end - start) << "s";
		flushAsync();
	}

	void RommPlaySessions::flush()
	{
		RommConfig config = RommConfig::load();
		if (!config.syncPlaySessions || !config.isUsable())
			return;

		std::vector<Session> queue;
		{
			std::unique_lock<std::mutex> lock(sQueueMutex);
			queue = readQueue();
		}

		if (queue.empty())
			return;

		RommClient client(config);
		std::set<size_t> done;   // sent (created or duplicate) or refused for good

		for (size_t first = 0; first < queue.size(); first += MAX_BATCH)
		{
			size_t last = std::min(queue.size(), first + MAX_BATCH);

			std::string body;
			es_romm_sessions_write({ queue.data() + first, last - first }, true, &body, Utils::RustText::append);

			HttpResult res = client.postJson("/api/play-sessions", body, &sCancel);

			if (res.status == 403)
			{
				// Paired before play sessions were requested: the token lacks roms.user.write
				sMissingPermission = true;
				LOG(LogWarning) << "RomM: this device is not allowed to send play sessions, pair it again";
				break;
			}

			if (!res.ok())
				break;   // keep the queue, retried later

			sMissingPermission = false;

			// "created" and "duplicate" are done; "error" (e.g. the game no longer exists) would never succeed
			for (size_t i = first; i < last; i++)
				done.insert(i);

			Utils::Json::Document doc;
			if (doc.parse(res.body) && doc.root().isObject())
			{
				LOG(LogInfo) << "RomM: play sessions sent, " << Json::integer(doc.root(), "created_count", 0) << " created, " << Json::integer(doc.root(), "skipped_count", 0) << " skipped";
			}
		}

		if (done.empty())
			return;

		// Remove what was handled; keep what was queued meanwhile
		std::unique_lock<std::mutex> lock(sQueueMutex);
		const std::vector<Session> current = readQueue();
		std::vector<Session> handled;
		handled.reserve(done.size());
		for (auto i : done)
			handled.push_back(queue[i]);

		std::vector<Session> remaining;
		es_romm_sessions_remaining({ current.data(), current.size() }, { handled.data(), handled.size() }, &remaining, [](void* out, const Session* session)
		    { static_cast<std::vector<Session>*>(out)->push_back(*session); });

		writeQueue(remaining);
	}

	void RommPlaySessions::flushAsync()
	{
		std::unique_lock<std::mutex> lock(sThreadMutex);
		if (sSending)
			return;   // the running send picks up what is queued now at its next pass

		if (sThread.joinable())
			sThread.join();

		sSending = true;
		sThread = std::thread([]
		    {
			flush();
			sSending = false; });
	}

	void RommPlaySessions::stop()
	{
		sCancel = true;

		std::thread worker;
		{
			std::unique_lock<std::mutex> lock(sThreadMutex);
			worker = std::move(sThread);
		}

		if (worker.joinable())
			worker.join();

		sCancel = false;   // a later send (e.g. after a reload) must not be cancelled
	}

	size_t RommPlaySessions::pendingCount()
	{
		std::unique_lock<std::mutex> lock(sQueueMutex);
		return readQueue().size();
	}

	bool RommPlaySessions::missingPermission()
	{
		return sMissingPermission;
	}
}   // namespace Romm
