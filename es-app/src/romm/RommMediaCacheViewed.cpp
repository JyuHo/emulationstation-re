// Viewing times of the RomM games: the selected game is remembered so that the planner keeps its
// media, and the small text file survives restarts. The store and its file are in Rust
// (rust/es-utils/src/romm_viewed.rs).
#include "romm/RommMediaCache.h"

#include "es_rust.h"
#include "romm/RommConfig.h"
#include "utils/RustText.h"

#include <ctime>

namespace Romm
{
	void noteGameViewed(int romId)
	{
		es_romm_viewed_note(romId, static_cast<int64_t>(time(nullptr)));
	}

	long long gameLastViewed(int romId)
	{
		return es_romm_viewed_last(romId);
	}

	void loadViewed(const std::string& baseUrl)
	{
		const std::string file = getServerCacheDir(baseUrl) + "/viewed.txt";
		es_romm_viewed_load(Utils::RustText::view(file));
	}

	void saveViewed()
	{
		es_romm_viewed_save();
	}
}   // namespace Romm
