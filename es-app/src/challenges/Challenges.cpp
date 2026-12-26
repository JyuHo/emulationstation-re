#include "challenges/Challenges.h"

#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "SystemConf.h"
#include "challenges/ChallengeRanking.h"
#include "challenges/ChallengeServer.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/md5.h"

#include <algorithm>
#include <set>
#include <tuple>

namespace
{
	std::string serverUrl()
	{
		return Utils::String::trim(SystemConf::getInstance()->get(Challenges::CONF_URL));
	}

	std::string playerName()
	{
		return Utils::String::trim(SystemConf::getInstance()->get(Challenges::CONF_PLAYER));
	}

	ChallengeServer server()
	{
		return ChallengeServer(serverUrl(), playerName(), Utils::String::trim(SystemConf::getInstance()->get(Challenges::CONF_TOKEN)));
	}

	// Each server has its own file, so that a new address never shows the challenges of the old one
	std::string cachedList()
	{
		return Paths::getCachePath() + "/challenges/" + md5(serverUrl()) + ".json";
	}

	std::vector<std::shared_ptr<const Challenge>> read(const std::string& path, const std::string& json, Challenge::Source source)
	{
		std::vector<std::string> errors;
		auto challenges = Challenge::read(json, source, errors);
		for (const std::string& error : errors)
			LOG(LogWarning) << "Challenges: " << path << ": " << error;
		return challenges;
	}

	// One definition per .json file
	void readFolder(const std::string& path, Challenge::Source source, std::vector<std::shared_ptr<const Challenge>>& challenges)
	{
		if (!Utils::FileSystem::isDirectory(path))
			return;

		auto files = Utils::FileSystem::getDirContent(path);
		files.sort();
		for (const std::string& file : files)
			if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) == ".json")
				for (auto& challenge : read(file, Utils::FileSystem::readAllText(file), source))
					challenges.push_back(std::move(challenge));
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
	return !serverUrl().empty();
}

Challenges::List Challenges::load()
{
	List list;

	if (hasServer())
	{
		const std::string path = cachedList();
		std::string json;
		std::vector<std::shared_ptr<const Challenge>> challenges;

		if (server().challenges(json, list.error))
		{
			challenges = read(serverUrl(), json, Challenge::Source::Server);
			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(path));
			Utils::FileSystem::writeAllText(path, json);
		}
		else if (Utils::FileSystem::exists(path))
			challenges = read(path, Utils::FileSystem::readAllText(path), Challenge::Source::Server);

		list.challenges = std::move(challenges);
	}

	readFolder(folder(), Challenge::Source::Player, list.challenges);
	readFolder(ResourceManager::getInstance()->getResourcePath(":/challenges"), Challenge::Source::Official, list.challenges);

	// The scores go to the server: its definition is the right one. Then comes the one of the player
	std::set<std::string> known;
	std::erase_if(list.challenges, [&known](const auto& challenge)
	    { return !known.insert(challenge->id).second; });

	// The ones that end first, first
	const auto order = [](const std::shared_ptr<const Challenge>& challenge)
	{
		int64_t days = 0;
		const Challenge::State state = challenge->state(days);
		return std::make_tuple(state, days < 0, days);
	};
	std::ranges::stable_sort(list.challenges, {}, order);
	return list;
}

Challenges::Ranking Challenges::synchronize(const Challenge& challenge)
{
	if (!challenge.isRanked())
		return {};

	const auto runs = history().runs(challenge.id, challenge.isTimed);
	const auto best = std::ranges::find_if(runs, &ChallengeRun::counts);   // they are sorted
	const bool isNew = best != runs.cend() && !best->sent;
	bool isSent = false;
	Ranking ranking;
	if (challenge.source == Challenge::Source::Official)
	{
		ranking = ChallengeRanking::ask(challenge, runs);
		isSent = isNew && ranking.own.place > 0 && ranking.own.score == best->score;
	}
	else
	{
		std::string sendError;
		if (isNew && playerName().empty())
			sendError = _("Choose a player name in the settings to send your scores");
		else if (isNew)
			isSent = server().send(challenge.id, *best, sendError);
		server().scores(challenge, ranking.scores, ranking.error);
		if (!sendError.empty())
			ranking.error = sendError;
	}

	if (isSent && !history().markSent(best->key))
		LOG(LogWarning) << "Challenges: cannot write " << history().path();
	return ranking;
}
