#include "challenges/Challenges.h"

#include "Log.h"
#include "Paths.h"
#include "SystemConf.h"
#include "challenges/ChallengeServer.h"
#include "es_rust_challenge_app.h"
#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <utility>
#include <vector>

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
		std::string path;
		es_challenges_cache_path(Utils::RustText::view(Paths::getCachePath()), Utils::RustText::view(serverUrl()), &path, Utils::RustText::append);
		return path;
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

		const auto content = Utils::FileSystem::getDirContent(path);
		std::vector<EsText> paths;
		paths.reserve(content.size());
		for (const std::string& file : content)
			paths.push_back(Utils::RustText::view(file));
		std::vector<std::string> files;
		es_challenges_json_files(paths.data(), paths.size(), &files, Utils::RustText::addItem);
		for (const std::string& file : files)
			for (auto& challenge : read(file, Utils::FileSystem::readAllText(file), source))
				challenges.push_back(std::move(challenge));
	}
}   // namespace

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
	std::vector<const EsChallenge*> items;
	items.reserve(list.challenges.size());
	for (const auto& challenge : list.challenges)
		items.push_back(challenge->get());
	std::vector<size_t> order(items.size());
	const size_t kept = es_challenges_order(items.data(), items.size(), order.data());
	std::vector<std::shared_ptr<const Challenge>> keptChallenges;
	keptChallenges.reserve(kept);
	for (size_t index = 0; index < kept; ++index)
		keptChallenges.push_back(std::move(list.challenges[order[index]]));
	list.challenges = std::move(keptChallenges);
	return list;
}
