// Result of the HfsDB scraper for one game, filtered for arcade systems whose result must belong to
// the exact system.
#include "ApiKeys.h"

#ifdef HFS_DEV_LOGIN

#include "scrapers/HfsDBInternal.h"

#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"

namespace
{
	bool isOfOtherSystem(const HfsDB::Game& game)
	{
		if (game.system < 0)
			return false;

		for (const auto& [platform, id] : HfsDBDetail::platformIds())
			if (platform != PlatformIds::ARCADE && platform != PlatformIds::NEOGEO && platform != PlatformIds::MODEL3 &&
			    Utils::String::toInteger(id) == game.system)
				return true;

		return false;
	}
}   // namespace

void HfsDBDetail::processGame(const HfsDB::Game& game, std::vector<ScraperSearchResult>& results, bool arcadeGame)
{
	if (arcadeGame && isOfOtherSystem(game))
		return;

	ScraperSearchResult result("HfsDB");
	result.mdl.set(MetaDataId::Name, game.name);
	result.mdl.set(MetaDataId::Desc, game.description);
	result.mdl.set(MetaDataId::Developer, game.developer);
	result.mdl.set(MetaDataId::Publisher, game.publisher);
	result.mdl.set(MetaDataId::Genre, game.genre);
	result.mdl.set(MetaDataId::Players, game.players);

	for (const std::string& release : game.releaseDates)
	{
		Utils::Time::DateTime date = Utils::Time::stringToTime(release, "%Y-%m-%dT%H:%M:%S");
		if (!release.empty() && date.isValid())
		{
			result.mdl.set(MetaDataId::ReleaseDate, date);
			break;
		}
	}

	result.mdl.set(MetaDataId::Rating, "-1");

	applyMediaUrls(game, result);

	if (!result.mdl.get(MetaDataId::Desc).empty() || !result.urls.empty())
		results.push_back(result);
}

#endif
