#include "challenges/Challenge.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <utility>

using namespace Utils;

namespace
{
	struct Reading
	{
		std::vector<std::shared_ptr<const Challenge>> challenges;
		bool fromServer;
	};
}   // namespace

Challenge::Challenge(EsChallenge* challenge, bool fromServer)
    : Challenge(challenge, es_challenge_info(challenge), fromServer)
{
}

Challenge::Challenge(EsChallenge* challenge, const EsChallengeInfo& info, bool fromServer)
    : id(RustText::text(info.id)), name(RustText::text(info.name)), description(RustText::text(info.description)),
      system(RustText::text(info.system)), core(RustText::text(info.core)), fromServer(fromServer),
      mChallenge(challenge, es_challenge_close)
{
}

std::vector<std::shared_ptr<const Challenge>> Challenge::read(std::string_view json, bool fromServer, std::vector<std::string>& errors)
{
	Reading reading{ {}, fromServer };
	auto add = [](void* out, EsChallenge* challenge) noexcept
	{
		auto reading = static_cast<Reading*>(out);
		reading->challenges.push_back(std::make_shared<const Challenge>(challenge, reading->fromServer));
	};
	es_challenges_read(RustText::view(json), &reading, add, &errors, RustText::addItem);
	return std::move(reading.challenges);
}

std::vector<std::string> Challenge::games() const
{
	std::vector<std::string> games;
	es_challenge_games(get(), &games, RustText::addItem);
	return games;
}

std::vector<std::string> Challenge::hashes() const
{
	std::vector<std::string> hashes;
	es_challenge_hashes(get(), &hashes, RustText::addItem);
	return hashes;
}

std::map<std::string, std::string, std::less<>> Challenge::coreOptions() const
{
	std::map<std::string, std::string, std::less<>> options;
	es_challenge_options(get(), &options, [](void* out, EsText key, EsText value) noexcept
	    { (*static_cast<std::map<std::string, std::string, std::less<>>*>(out))[RustText::text(key)] = RustText::text(value); });
	return options;
}

Challenge::State Challenge::state(int64_t& days) const
{
	switch (es_challenge_period(get(), &days))
	{
	case 0:
		return State::Running;
	case 1:
		return State::Coming;
	default:
		return State::Over;
	}
}

std::vector<ChallengeRun> ChallengeHistory::runs(const std::string& challengeId) const
{
	std::vector<ChallengeRun> runs;
	es_challenge_runs(RustText::view(mPath), RustText::view(challengeId), &runs, [](void* out, const EsChallengeRun* run) noexcept
	    { static_cast<std::vector<ChallengeRun>*>(out)->push_back(
		      { RustText::text(run->key), RustText::text(run->refused), run->time, run->score, run->seconds, run->finished, run->sent }); });
	return runs;
}

bool ChallengeHistory::markSent(const std::string& key) const
{
	return es_challenge_sent(RustText::view(mPath), RustText::view(key));
}

ChallengeSession::ChallengeSession(std::shared_ptr<const Challenge> challenge, uint16_t port, const std::vector<int64_t>& scores, const Messages& messages)
    : mChallenge(std::move(challenge)),
      mWatch(es_challenge_watch(mChallenge->get(), port, { scores.data(), scores.size() }, RustText::view(messages.started),
          RustText::view(messages.continued), RustText::view(messages.settings), RustText::view(messages.rank)))
{
}

ChallengeSession::~ChallengeSession()
{
	if (mWatch != nullptr)
		es_challenge_abandon(mWatch);
}

EsChallengeSession ChallengeSession::finish(const ChallengeHistory& history)
{
	EsChallengeWatch* watch = std::exchange(mWatch, nullptr);
	if (watch == nullptr)
		return {};

	return es_challenge_finish(watch, mChallenge->get(), RustText::view(history.path()));
}

bool readChallengeScores(std::string_view json, std::vector<ChallengeScore>& scores)
{
	scores.clear();
	return es_challenge_scores(RustText::view(json), &scores, [](void* out, EsText player, int64_t score, bool finished) noexcept
	    { static_cast<std::vector<ChallengeScore>*>(out)->push_back({ RustText::text(player), score, finished }); });
}
