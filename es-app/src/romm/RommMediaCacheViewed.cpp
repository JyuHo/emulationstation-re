// Viewing times of the RomM games: the selected game is remembered here so that the planner keeps
// its media, and the small text file survives restarts. The list is written atomically on shutdown.
#include "romm/RommMediaCache.h"

#include "romm/RommConfig.h"
#include "romm/RommWork.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>
#include <unordered_map>

namespace Romm
{
	// ---------------------------------------------------------------------------------------------
	// Viewed (selected) games
	// ---------------------------------------------------------------------------------------------

	static std::mutex sViewedMutex;
	static std::unordered_map<int, long long> sViewed;
	static std::string sViewedFile;
	static bool sViewedChanged = false;

	void noteGameViewed(int romId)
	{
		if (romId <= 0)
			return;

		std::unique_lock<std::mutex> lock(sViewedMutex);
		sViewed[romId] = (long long)time(nullptr);
		sViewedChanged = true;
	}

	long long gameLastViewed(int romId)
	{
		std::unique_lock<std::mutex> lock(sViewedMutex);
		auto it = sViewed.find(romId);
		return it == sViewed.cend() ? 0 : it->second;
	}

	void loadViewed(const std::string& baseUrl)
	{
		std::unique_lock<std::mutex> lock(sViewedMutex);
		std::string file = getServerCacheDir(baseUrl) + "/viewed.txt";
		if (file == sViewedFile)
			return;

		sViewedFile = file;
		sViewed.clear();
		sViewedChanged = false;

		if (Utils::FileSystem::exists(file, false))
		{
			for (auto& line : Utils::String::split(Utils::FileSystem::readAllText(file), '\n', true))
			{
				int romId = 0;
				long long when = 0;
				if (sscanf(line.c_str(), "%d %lld", &romId, &when) == 2 && romId > 0)   // NOLINT(bugprone-unchecked-string-to-number-conversion)
					sViewed[romId] = when;
			}
		}
	}

	void saveViewed()
	{
		std::unique_lock<std::mutex> lock(sViewedMutex);
		if (!sViewedChanged || sViewedFile.empty())
			return;

		std::string text;
		for (auto& item : sViewed)
			text += std::to_string(item.first) + " " + std::to_string(item.second) + "\n";

		Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(sViewedFile));
		writeFileAtomic(sViewedFile, text);
		sViewedChanged = false;
	}
}   // namespace Romm
