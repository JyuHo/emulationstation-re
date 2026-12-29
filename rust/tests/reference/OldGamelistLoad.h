#pragma once
#ifndef ES_REFERENCE_OLD_GAMELIST_LOAD_H
#define ES_REFERENCE_OLD_GAMELIST_LOAD_H

// The C++ code of findOrCreateFile and loadGamelistFile that es-utils/src/gamelist_load.rs replaced. The files are numbers,
// and each change or line of the log is told to `Files`.

#include "es_rust.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

namespace old_gamelist
{
	enum FileType
	{
		GAME = 1,
		FOLDER = 2
	};

	struct Entry
	{
		std::string tag;
		std::string path;
	};

	inline std::string extensionOf(const std::string& path)
	{
		const std::string name = path.substr(path.find_last_of('/') + 1);
		const size_t point = name.find_last_of('.');
		return point == std::string::npos ? "" : name.substr(point);
	}

	// The part of the path after the folder
	inline std::string removeCommonPath(const std::string& path, const std::string& common, bool& contains)
	{
		contains = path.size() > common.size() + 1 && path.compare(0, common.size(), common) == 0 && path[common.size()] == '/';
		return contains ? path.substr(common.size() + 1) : path;
	}

	inline std::vector<std::string> getPathList(const std::string& path)
	{
		std::vector<std::string> names;
		size_t start = 0;
		while (start <= path.size())
		{
			const size_t end = std::min(path.find('/', start), path.size());
			if (end > start)
				names.push_back(path.substr(start, end - start));
			start = end + 1;
		}
		return names;
	}

	template <typename Files>
	int findOrCreateFile(Files& files, const std::string& path, FileType type)
	{
		if (const int known = files.find(path); known >= 0)
			return known;

		bool contains = false;
		const std::string relative = removeCommonPath(path, files.root, contains);
		if (!contains)
		{
			files.log("outside");
			return -1;
		}

		const auto pathList = getPathList(relative);
		int treeNode = 0;
		for (size_t i = 0; i < pathList.size(); ++i)
		{
			const std::string key = files.pathOf(treeNode) + "/" + pathList[i];
			int item = files.find(key);
			if (item >= 0)
			{
				if (files.isFolder(item))
					treeNode = item;
				else
					return item;
			}

			if (i + 1 == pathList.size())
			{
				if (type == FOLDER)
				{
					files.log("folder");
					return -1;
				}
				if (!files.isValidExtension(extensionOf(path)))
				{
					files.log("extension");
					return -1;
				}
				if (files.isArcadeAsset(path))
					return -2;
				return files.add(treeNode, path, key, false);
			}

			if (item < 0)
			{
				if (type == FOLDER)
				{
					files.log("folder");
					return -1;
				}
				treeNode = files.add(treeNode, key, key, true);
			}
		}
		return -1;
	}

	template <typename Files>
	void loadGamelist(Files& files, const std::vector<Entry>& entries, bool trustGamelist, bool fromFile, int maxDepth)
	{
		if (trustGamelist)
			maxDepth = 0;
		for (const Entry& entry : entries)
		{
			FileType type = GAME;
			if (entry.tag == "folder")
				type = FOLDER;
			else if (entry.tag != "game")
				continue;

			const std::string path = files.resolve(entry.path);
			int file = -1;
			if (trustGamelist)
				file = findOrCreateFile(files, path, type);
			else
			{
				file = files.find(path);
				if (file < 0)
				{
					bool beyondIndexDepth = false;
					if (fromFile && maxDepth > 0)
					{
						bool contains = false;
						const std::string relative = removeCommonPath(path, files.root, contains);
						beyondIndexDepth = contains && static_cast<int>(getPathList(relative).size()) - 1 > maxDepth;
					}
					if ((!fromFile || beyondIndexDepth) && files.isValidExtension(extensionOf(path)) && files.exists(path))
						file = findOrCreateFile(files, path, type);
					else
					{
						files.log("missing");
						continue;
					}
				}
			}

			if (file == -2)   // the asset of an arcade machine was made, then left out
				continue;
			if (file < 0)
			{
				files.log("error");
				continue;
			}
			files.load(file, path, type == FOLDER);
		}
	}
}   // namespace old_gamelist

#endif   // ES_REFERENCE_OLD_GAMELIST_LOAD_H
