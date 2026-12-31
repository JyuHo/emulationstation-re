#include "romm/RommPlaySessions.h"
#include "es_rust.h"
#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"

#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

// The queue file, its batches and the answers of the server are in Rust: rust/es-utils/src/romm_sessions.rs.
// The thread, the request and the file path stay here.

namespace Romm
{
	static std::mutex sQueueMutex;    // the queue file
	static std::mutex sThreadMutex;   // the sender thread
	static std::thread sThread;
	static std::atomic<bool> sSending(false);
	static std::atomic<bool> sMissingPermission(false);
	static std::atomic<bool> sCancel(false);

	using Session = EsRommSession;
	using Utils::RustText::append;
	using Utils::RustText::view;

	std::string RommPlaySessions::getQueuePath()
	{
		return getConfigDirectory() + "/play-sessions.txt";
	}

	void RommPlaySessions::record(const std::string& gamePath, time_t start, time_t end)
	{
		RommConfig config = RommConfig::load();
		if (!config.syncPlaySessions || !config.isUsable())
			return;

		const Session session{ RommCatalog::getRomId(gamePath), static_cast<int64_t>(start), static_cast<int64_t>(end) };
		if (!es_romm_session_valid(&session))
			return;   // not a RomM game

		{
			std::unique_lock<std::mutex> lock(sQueueMutex);
			es_romm_sessions_queue_append(view(getQueuePath()), &session);
		}

		LOG(LogInfo) << "RomM: play session queued, rom " << session.game << ", " << (session.end - session.start) << "s";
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
			es_romm_sessions_queue_read(view(getQueuePath()), &queue, [](void* out, const Session* session) noexcept
			    { static_cast<std::vector<Session>*>(out)->push_back(*session); });
		}

		if (queue.empty())
			return;

		RommClient client(config);
		std::vector<Session> handled;   // sent (created or duplicate) or refused for good

		for (size_t first = 0; first < queue.size();)
		{
			const size_t last = es_romm_sessions_batch_end(queue.size(), first);

			std::string body;
			es_romm_sessions_write({ queue.data() + first, last - first }, true, &body, append);

			HttpResult res = client.postJson("/api/play-sessions", body, &sCancel);
			const uint8_t outcome = es_romm_sessions_response_status(res.status);

			if (outcome == 1)
			{
				// Paired before play sessions were requested: the token lacks roms.user.write
				sMissingPermission = true;
				LOG(LogWarning) << "RomM: this device is not allowed to send play sessions, pair it again";
				break;
			}

			if (outcome != 2)
				break;   // keep the queue, retried later

			sMissingPermission = false;

			// "created" and "duplicate" are done; "error" (e.g the game no longer exists) would never succeed
			for (size_t i = first; i < last; i++)
				handled.push_back(queue[i]);

			EsRommSessionCounts counts{};
			if (es_romm_sessions_response_counts(view(res.body), &counts))
				LOG(LogInfo) << "RomM: play sessions sent, " << counts.created << " created, " << counts.skipped << " skipped";

			first = last;
		}

		if (handled.empty())
			return;

		// Remove what was handled; keep what was queued meanwhile
		std::unique_lock<std::mutex> lock(sQueueMutex);
		es_romm_sessions_queue_remove_handled(view(getQueuePath()), { handled.data(), handled.size() });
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
		return es_romm_sessions_queue_pending(view(getQueuePath()));
	}

	bool RommPlaySessions::missingPermission()
	{
		return sMissingPermission;
	}
}   // namespace Romm
