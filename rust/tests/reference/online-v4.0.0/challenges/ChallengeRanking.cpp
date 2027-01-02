#include "challenges/ChallengeRanking.h"

#include "LocaleES.h"
#include "online/OnlineAvatar.h"
#include "online/OnlineKey.h"
#include "online/OnlineProfile.h"
#include "utils/RustText.h"
#include "versus/VersusHttp.h"

#include <algorithm>
#include <chrono>

using Utils::RustText::view;

namespace
{
	std::string question(const Challenge& challenge, const std::vector<ChallengeRun>& runs)
	{
		const auto profile = OnlineProfile::load();
		const std::string name = profile ? profile->name : "";
		const std::string key = profile ? OnlineKey::own() : "";
		const std::string avatar = profile ? OnlineAvatar::name(profile->avatar) : "";
		const EsVersusPlayer player = { view(name), view(key), view(avatar), static_cast<uint8_t>(profile ? profile->color : 0) };

		EsChallengeBest best{};
		const auto run = std::ranges::find_if(runs, &ChallengeRun::counts);   // they are sorted
		if (run != runs.cend())
			best = { run->score, run->seconds, run->finished };

		std::string question;
		es_challenge_ask_ranking(view(challenge.id), &player, &best, &question, Utils::RustText::append);
		return question;
	}

	void addScore(void* out, EsText player, int64_t score, bool finished) noexcept
	{
		static_cast<std::vector<ChallengeScore>*>(out)->push_back({ Utils::RustText::text(player), score, finished });
	}
}   // namespace

Challenges::Ranking ChallengeRanking::ask(const Challenge& challenge, const std::vector<ChallengeRun>& runs)
{
	// the player looks at a waiting page meanwhile
	constexpr auto patience = std::chrono::seconds(10);

	const auto end = std::chrono::steady_clock::now() + patience;
	Challenges::Ranking ranking;
	const std::string answer = VersusHttp::ask("/v1/scores", question(challenge, runs), [end]
	    { return std::chrono::steady_clock::now() > end; }, ranking.error);
	if (answer.empty() && ranking.error.empty())
		ranking.error = _("The server does not answer");
	else if (ranking.error.empty() && !es_challenge_ranking(view(answer), &ranking.own, &ranking.scores, addScore))
		ranking.error = _("The ranking of the server cannot be read");
	return ranking;
}
