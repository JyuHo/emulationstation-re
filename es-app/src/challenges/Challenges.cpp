#include "challenges/Challenges.h"

#include "ApiSystem.h"
#include "FileData.h"
#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "challenges/ChallengeServer.h"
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

	std::vector<std::shared_ptr<const Challenge>> read(const std::string& path, const std::string& json, bool fromServer)
	{
		std::vector<std::string> errors;
		auto challenges = Challenge::read(json, fromServer, errors);
		for (const std::string& error : errors)
			LOG(LogWarning) << "Challenges: " << path << ": " << error;
		return challenges;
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
			challenges = read(serverUrl(), json, true);
			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(path));
			Utils::FileSystem::writeAllText(path, json);
		}
		else if (Utils::FileSystem::exists(path))
			challenges = read(path, Utils::FileSystem::readAllText(path), true);

		list.challenges = std::move(challenges);
	}

	if (Utils::FileSystem::isDirectory(folder()))
	{
		auto files = Utils::FileSystem::getDirContent(folder());
		files.sort();
		for (const std::string& file : files)
			if (Utils::String::toLower(Utils::FileSystem::getExtension(file)) == ".json")
				for (auto& challenge : read(file, Utils::FileSystem::readAllText(file), false))
					list.challenges.push_back(std::move(challenge));
	}

	// The scores go to the server: its definition is the right one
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
	Ranking ranking;
	if (!challenge.fromServer || !hasServer())
		return ranking;

	std::string sendError;
	const auto runs = history().runs(challenge.id);
	const auto best = std::ranges::find_if(runs, &ChallengeRun::counts);   // they are sorted
	if (best != runs.cend() && !best->sent)
	{
		if (playerName().empty())
			sendError = _("Choose a player name in the settings to send your scores");
		else if (server().send(challenge.id, *best, sendError) && !history().markSent(best->key))
			LOG(LogWarning) << "Challenges: cannot write " << history().path();
	}

	server().scores(challenge.id, ranking.scores, ranking.error);
	if (!sendError.empty())
		ranking.error = sendError;
	return ranking;
}

FileData* Challenges::findGame(const Challenge& challenge)
{
	SystemData* system = SystemData::getSystem(challenge.system);
	if (system == nullptr || system->getRootFolder() == nullptr)
		return nullptr;

	const auto files = system->getRootFolder()->getFilesRecursive(GAME);
	for (const std::string& name : challenge.games())   // the first name is the best one
		for (FileData* file : files)
			if (!file->isRemote() && Utils::String::compareIgnoreCase(Utils::FileSystem::getStem(file->getPath()), name) == 0)
				return file;

	return nullptr;
}

bool Challenges::isRightVersion(const Challenge& challenge, FileData* game)
{
	const auto hashes = challenge.hashes();
	if (hashes.empty())
		return true;

	// the game, or the archive that has it
	for (bool inArchive : { true, false })
		if (std::ranges::find(hashes, Utils::String::toLower(ApiSystem::getInstance()->getMD5(game->getPath(), inArchive))) != hashes.cend())
			return true;

	return false;
}
