#include "romm/RommPlaySessions.h"
#include "es_rust.h"
#include "romm/RommHost.h"
#include "utils/RustText.h"

// The queue file, the thread and the requests are in Rust: rust/es-utils/src/romm_sessions.rs.

namespace Romm
{
	void RommPlaySessions::record(const std::string& gamePath, time_t start, time_t end)
	{
		es_romm_play_sessions_record(host(), Utils::RustText::view(gamePath), start, end);
	}

	void RommPlaySessions::flush()
	{
		es_romm_play_sessions_flush(host());
	}

	void RommPlaySessions::flushAsync()
	{
		es_romm_play_sessions_flush_in_background(host());
	}

	void RommPlaySessions::stop()
	{
		es_romm_play_sessions_stop();
	}

	size_t RommPlaySessions::pendingCount()
	{
		return es_romm_play_sessions_pending(host());
	}

	bool RommPlaySessions::missingPermission()
	{
		return es_romm_play_sessions_refused();
	}
}   // namespace Romm
