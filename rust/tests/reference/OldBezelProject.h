#pragma once

// The C++ code that es-utils/src/bezel_project.rs replaced. The requests, the folders and the games are given, the texts are
// not translated, and a bezel that is already there is copied for the other games too, as in the new code.

#include "FakeWeb.h"
#include "reference/BezelProjectList.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace old_bezelproject
{
	struct Entry
	{
		System system;
		bool installed = false;
	};

	struct Games
	{
		std::string folder;
		std::set<std::string> extensions;
	};

	class Installer
	{
	public:
		FakeWeb& web;
		std::string own;
		std::string cache;
		std::string set;

		Installer(FakeWeb& requests, const std::string& place)
		    : web(requests), own(place + "/own"), cache(place + "/cache"), set(place + "/set")
		{
		}

		std::vector<Entry> list(const std::set<std::string>& known, std::string* error)
		{
			std::vector<Entry> entries;
			std::set<std::string> seen;
			for (const auto& system : readSystems(error))
			{
				if (!seen.insert(system.name).second || known.count(system.name) == 0)
					continue;
				entries.push_back({ system, Utils::FileSystem::exists(gamesPath(system.name), false) });
			}
			return entries;
		}

		std::pair<std::string, int> install(const std::string& name, const Games* esSystem, const std::function<void(const std::string&)>& report)
		{
			std::string error;
			System system;
			bool found = false;
			for (const auto& item : readSystems(&error))
			{
				if (item.name == name)
				{
					system = item;
					found = true;
					break;
				}
			}
			if (!found)
				return { error.empty() ? "The Bezel Project has no bezels for this system" : error, 1 };
			if (esSystem == nullptr)
				return { "Unknown system " + name, 1 };

			report("Downloading the list of bezels");
			auto index = parseIndex(readList("tbp_" + name + ".txt", LISTS_URL + "thebezelproject/tbp_" + name + ".txt", &error));
			if (index.empty())
				return { error.empty() ? "The Bezel Project has no bezels for this system" : error, 1 };

			auto bezels = byMatchKey(index);
			std::string games = gamesPath(name);
			Utils::FileSystem::createDirectory(games);
			Utils::FileSystem::createDirectory(set + "/systems");

			std::string systemUrl = systemBezelUrl(system);
			bool hasSystemBezel = Utils::FileSystem::exists(systemBezelPath(name), false);
			if (!systemUrl.empty() && !hasSystemBezel)
				hasSystemBezel = download(systemUrl, systemBezelPath(name));

			std::vector<std::pair<std::string, Bezel>> wanted;
			std::set<std::string> names;
			for (const auto& path : Utils::FileSystem::getDirContent(esSystem->folder, true))
			{
				if (!isGame(*esSystem, path))
					continue;
				std::string stem = Utils::FileSystem::getStem(path);
				auto it = bezels.find(matchKey(Utils::FileSystem::getFileName(path)));
				if (it != bezels.cend() && names.insert(stem).second)
					wanted.push_back({ stem, it->second });
			}

			int done = 0, failures = 0;
			std::map<std::string, std::string> downloaded;
			for (const auto& [stem, bezel] : wanted)
			{
				done++;
				report(std::to_string(done) + "/" + std::to_string(wanted.size()) + "  " + stem);

				std::string target = games + "/" + stem + ".png";
				if (Utils::FileSystem::exists(target, false) && Utils::FileSystem::getFileMd5(target) == bezel.md5)
				{
					downloaded.emplace(bezel.file, target);
					continue;
				}

				auto previous = downloaded.find(bezel.file);
				bool ok = previous != downloaded.cend() ? Utils::FileSystem::copyFile(previous->second, target) : download(bezelUrl(system, bezel.file), target);
				if (ok)
					downloaded.emplace(bezel.file, target);
				else if (++failures > MAX_FAILURES)
					return { "Too many downloads failed", 1 };
			}

			if (wanted.empty() && !hasSystemBezel)
				return { "None of your games has a bezel", 1 };
			return { std::to_string((int)wanted.size() - failures), 0 };
		}

		std::pair<std::string, int> remove(const std::string& name)
		{
			if (name.empty() || name.find('/') != std::string::npos || name == "." || name == "..")
				return { "Unknown system", 1 };

			std::string games = gamesPath(name);
			if (Utils::FileSystem::isDirectory(games))
				Utils::FileSystem::deleteDirectoryFiles(games, true);
			Utils::FileSystem::removeFile(systemBezelPath(name));
			return { "", Utils::FileSystem::exists(games, false) ? 1 : 0 };
		}

	private:
		const std::string LISTS_URL = "https://updates.batocera.org/";
		const int MAX_FAILURES = 10;

		std::string readList(const std::string& name, const std::string& url, std::string* error)
		{
			std::string local = own + "/" + name;
			if (Utils::FileSystem::exists(local, false))
				return Utils::FileSystem::readAllText(local);

			std::string kept = cache + "/" + name;
			web.asked.push_back(url);
			auto answer = web.answers.find(url);
			if (answer != web.answers.cend())
			{
				Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(kept));
				Utils::FileSystem::writeAllText(kept, answer->second);
				return answer->second;
			}
			if (Utils::FileSystem::exists(kept, false))
				return Utils::FileSystem::readAllText(kept);
			if (error)
				*error = web.error;
			return "";
		}

		std::vector<System> readSystems(std::string* error)
		{
			std::string why;
			auto systems = parseSystems(readList("tbp_systems.txt", LISTS_URL + "tbp_systems.txt", &why));
			if (systems.empty() && error)
				*error = why.empty() ? "The Bezel Project's systems list is empty" : why;
			return systems;
		}

		std::string gamesPath(const std::string& system)
		{
			return set + "/games/" + system;
		}

		std::string systemBezelPath(const std::string& system)
		{
			return set + "/systems/" + system + ".png";
		}

		static bool isGame(const Games& system, const std::string& path)
		{
			std::string fileName = Utils::FileSystem::getFileName(path);
			if (isIgnoredFile(fileName) || !Utils::FileSystem::isRegularFile(path))
				return false;
			if (system.extensions.empty())
				return true;
			std::string ext = Utils::FileSystem::getExtension(fileName);
			return system.extensions.count(ext) != 0 || system.extensions.count(Utils::String::toLower(ext)) != 0;
		}

		bool download(const std::string& url, const std::string& file)
		{
			std::string part = file + ".part";
			Utils::FileSystem::removeFile(part);
			web.asked.push_back(url + " > " + part);
			auto answer = web.answers.find(url);
			if (answer != web.answers.cend())
				Utils::FileSystem::writeAllText(part, answer->second);
			if (answer == web.answers.cend() || !Utils::FileSystem::exists(part, false))
			{
				Utils::FileSystem::removeFile(part);
				return false;
			}
			return Utils::FileSystem::renameFile(part, file);
		}
	};
}   // namespace old_bezelproject
