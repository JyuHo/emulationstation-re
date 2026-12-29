#pragma once
#ifndef ES_REFERENCE_OLD_GAME_SCAN_H
#define ES_REFERENCE_OLD_GAME_SCAN_H

// The C++ code of SystemData::populateFolder that es-utils/src/game_scan.rs replaced. The files are read with the standard
// library, and the tree is a list of lines: the folder of each game, then its path.

#include <algorithm>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace old_scan
{
	struct Options
	{
		std::string system;
		bool showHidden = false;
		int maxDepth = 0;
		std::function<bool(const std::string& path, const std::string& extension)> isGame;
	};

	inline std::string toLower(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](char c)
		    { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
		return text;
	}

	inline std::string extensionOf(const std::string& path)
	{
		const std::string name = path.substr(path.find_last_of('/') + 1);
		const size_t point = name.find_last_of('.');
		return point == std::string::npos ? "" : name.substr(point);
	}

	inline std::vector<std::string> populateFolder(const std::string& folderPath, const Options& options, int depth = 0)
	{
		std::vector<std::string> lines;
		std::error_code error;
		for (const auto& entry : std::filesystem::directory_iterator(folderPath, error))
		{
			const std::string filePath = entry.path().string();
			const std::string name = entry.path().filename().string();
			if (!options.showHidden && name[0] == '.')
				continue;

			if (options.isGame(filePath, toLower(extensionOf(filePath))))
			{
				lines.push_back(folderPath + " < " + filePath);
				continue;
			}

			if (!std::filesystem::is_directory(filePath, error))
				continue;

			const std::string fn = toLower(name);
			if (fn == "artwork")
				continue;

			static const std::set<std::string> excludedFolders = { "media", "medias", "images", "manuals", "videos", "assets", "html_arrm", "bezels", "fonts", "logs", "screenshots" };
			if (fn[0] == '.' || excludedFolders.find(fn) != excludedFolders.cend() || fn.rfind("downloaded_", 0) == 0)
				continue;
			if (options.system == "wiiu" && (fn == "content" || fn == "meta"))
				continue;
			if (options.system == "vpinball" && fn == "roms")
				continue;
			if (options.maxDepth > 0 && depth >= options.maxDepth)
				continue;

			// ignore folders that do not contain games
			const auto inside = populateFolder(filePath, options, depth + 1);
			if (inside.empty())
				continue;
			lines.push_back(folderPath + " < " + filePath + "/");
			lines.insert(lines.end(), inside.begin(), inside.end());
		}
		return lines;
	}
}   // namespace old_scan

#endif   // ES_REFERENCE_OLD_GAME_SCAN_H
