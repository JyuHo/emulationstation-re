// The C++ code of SystemConf that es-utils/src/config.rs replaced.
#include "SystemConf.h"

#include <cstdio>
#include <fstream>
#include <set>
#include <sys/stat.h>
#include <vector>

namespace Reference
{
	static std::set<std::string> dontRemoveValue{ // NOLINT
		{ "audio.device" }
	};

	// NOLINTNEXTLINE
	static std::map<std::string, std::string> defaults = {
		{ "kodi.enabled", "1" },
		{ "kodi.atstartup", "0" },
		{ "audio.bgmusic", "1" },
		{ "wifi.enabled", "0" },
		{ "system.hostname", "emulationstation" },
		{ "global.retroachievements", "0" },
		{ "global.retroachievements.hardcore", "0" },
		{ "global.retroachievements.leaderboards", "0" },
		{ "global.retroachievements.verbose", "0" },
		{ "global.retroachievements.screenshot", "0" },
		{ "global.retroachievements.username", "" },
		{ "global.retroachievements.password", "" },
		{ "global.netplay_public_announce", "1" },
		{ "global.ai_service_enabled", "0" },
	};

	bool loadSystemConf(const std::string& mSystemConfFile, std::map<std::string, std::string>& confMap)
	{
		std::string line;
		std::ifstream systemConf(mSystemConfFile);
		if (systemConf && systemConf.is_open())
		{
			while (std::getline(systemConf, line))
			{

				size_t idx = line.find('=');
				if (idx == std::string::npos || line.find('#') == 0 || line.find(';') == 0)
					continue;

				std::string key = line.substr(0, idx);
				std::string value = line.substr(idx + 1);
				if (!key.empty() && !value.empty())
					confMap[key] = value;
			}
			systemConf.close();

			// It holds the RetroAchievements password.
			chmod(mSystemConfFile.c_str(), S_IRUSR | S_IWUSR);
		}
		else
		{
			return false;
		}

		return true;
	}

	bool saveSystemConf(const std::string& mSystemConfFile, std::map<std::string, std::string>& confMap, const std::set<std::string>& changedConf)
	{
		const std::string mSystemConfFileTmp = mSystemConfFile + ".tmp";
		std::ifstream filein(mSystemConfFile);   // File to read from

		if (!filein)
		{
			return false;
		}

		/* Read all lines in a vector */
		std::vector<std::string> fileLines;
		std::string line;

		if (filein)
		{
			while (std::getline(filein, line))
				fileLines.push_back(line);

			filein.close();
		}

		static std::string removeID = "$^\xe9(p$^mpv$\xearpver$^vper$vper$^vper$vper$vper$^vperv^pervncvizn";

		/* Save new value if exists */
		for (auto& it : changedConf)
		{
			std::string key = it + "=";
			char key0 = key[0];

			bool lineFound = false;

			for (auto& currentLine : fileLines)
			{
				if (currentLine.size() < 3)
					continue;

				char fc = currentLine[0];
				if (fc != key0 && currentLine[1] != key0)
					continue;

				size_t idx = currentLine.find(key);
				if (idx == std::string::npos)
					continue;

				if (idx == 0 || (idx == 1 && (fc == ';' || fc == '#')))
				{
					std::string val = confMap[it];
					if ((!val.empty() && val != "auto") || dontRemoveValue.find(it) != dontRemoveValue.cend())
					{
						auto defaultValue = defaults.find(key);
						if (defaultValue != defaults.cend() && defaultValue->second == val)
							currentLine = removeID;
						else
							currentLine = key + val;
					}
					else
						currentLine = removeID;

					lineFound = true;
				}
			}

			if (!lineFound)
			{
				std::string val = confMap[it];
				if (!val.empty() && val != "auto")
					fileLines.push_back(key + val);
			}
		}

		std::ofstream fileout(mSystemConfFileTmp);   // Temporary file
		if (!fileout)
		{
			return false;
		}
		for (int i = 0; i < (int)fileLines.size(); i++)
		{
			if (fileLines[i] != removeID)
				fileout << fileLines[i] << "\n";
		}

		fileout.close();

		// The temporary file also holds the RetroAchievements password.
		chmod(mSystemConfFileTmp.c_str(), S_IRUSR | S_IWUSR);

		std::ifstream src(mSystemConfFileTmp, std::ios::binary);
		std::ofstream dst(mSystemConfFile, std::ios::binary);
		dst << src.rdbuf();
		dst.close();

		// It holds the RetroAchievements password.
		chmod(mSystemConfFile.c_str(), S_IRUSR | S_IWUSR);

		remove(mSystemConfFileTmp.c_str());

		return true;
	}
}   // namespace Reference
