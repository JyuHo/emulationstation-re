#include "romm/RommMediaCache.h"

#include "FileData.h"
#include "es_rust_romm_catalog.h"
#include "romm/RommHost.h"
#include "utils/RustText.h"

#include <ctime>

namespace Romm
{
	void onGameShown(FileData* game)
	{
		if (game == nullptr || game->getType() != GAME)
			return;

		FileData* source = game->getSourceFileData();
		const std::string path = source->getPath();
		es_romm_demand_show(host(), Utils::RustText::view(path), source->isRemote(), time(nullptr));
	}

	void stopOnDemand()
	{
		es_romm_demand_stop();
	}

	std::string mediaCacheText()
	{
		std::string text;
		es_romm_cache_text(host(), &text, Utils::RustText::append);
		return text;
	}
}   // namespace Romm
