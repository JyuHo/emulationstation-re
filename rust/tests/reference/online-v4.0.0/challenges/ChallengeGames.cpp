// Which file of the player is the game of a challenge

#include "ApiSystem.h"
#include "FileData.h"
#include "SystemData.h"
#include "challenges/Challenges.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "versus/VersusFiles.h"
#include "versus/VersusGames.h"

#include <algorithm>

namespace
{
	// VERSUS and CO-OP know some games by their content, so that everybody has the same one, whatever its name
	std::shared_ptr<const Versus> knownGame(const Challenge& challenge)
	{
		const auto names = challenge.games();
		for (const auto& versus : VersusGames::load())
		{
			const auto same = versus->games();
			if (versus->system == challenge.system && std::ranges::find_first_of(same, names) != same.cend())
				return versus;
		}
		return nullptr;
	}
}   // namespace

FileData* Challenges::findGame(const Challenge& challenge)
{
	if (challenge.hashes().empty())
		if (const auto known = knownGame(challenge))
			return VersusGames::findGame(*known);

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
	{
		const auto known = knownGame(challenge);
		return known == nullptr || VersusFiles::check(*known, game).isRight();
	}

	// the game, or the archive that has it
	for (bool inArchive : { true, false })
		if (std::ranges::find(hashes, Utils::String::toLower(ApiSystem::getInstance()->getMD5(game->getPath(), inArchive))) != hashes.cend())
			return true;

	return false;
}
