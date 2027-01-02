#include "challenges/Challenges.h"

#include "Paths.h"
#include "SystemConf.h"
#include "es_rust_online_challenges.h"
#include "resources/ResourceManager.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "versus/OnlinePlayHost.h"

using namespace Utils;

namespace
{
	void addChallenge(void* out, EsChallenge* challenge, uint8_t source) noexcept
	{
		static_cast<Challenges::List*>(out)->challenges.push_back(std::make_shared<const Challenge>(challenge, static_cast<Challenge::Source>(source)));
	}

	void addScore(void* out, EsText player, int64_t score, bool finished) noexcept
	{
		static_cast<Challenges::Ranking*>(out)->scores.push_back({ RustText::text(player), score, finished });
	}
}   // namespace

std::string Challenges::folder()
{
	return Paths::getDataPath() + "/challenges";
}

ChallengeHistory Challenges::history()
{
	return ChallengeHistory(Paths::getDataPath() + "/challenges-history.json");
}

bool Challenges::hasServer()
{
	return !String::trim(SystemConf::getInstance()->get(CONF_URL)).empty();
}

Challenges::List Challenges::load()
{
	const std::string cache = Paths::getCachePath();
	const std::string player = folder();
	const std::string official = ResourceManager::getInstance()->getResourcePath(":/challenges");
	const EsChallengeFolders folders{ RustText::view(cache), RustText::view(player), RustText::view(official) };
	List list;
	es_challenges_load(OnlinePlayHost::get(), &folders, &list, addChallenge, &list.error, RustText::append);
	return list;
}

Challenges::Ranking Challenges::synchronize(const Challenge& challenge)
{
	const std::string file = history().path();
	Ranking ranking;
	ranking.own = es_challenges_synchronize(OnlinePlayHost::get(), RustText::view(file), challenge.get(), static_cast<uint8_t>(challenge.source),
	    &ranking, addScore, &ranking.error, RustText::append);
	return ranking;
}
