#include "romm/RommDownloader.h"

#ifdef BATOCERA
#include <sys/wait.h>
#endif

#include <algorithm>
#include <set>
#include <mutex>
#include "romm/RommCatalog.h"
#include "romm/RommClient.h"
#include "romm/RommConfig.h"
#include "romm/RommMedia.h"
#include "romm/RommSync.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "Gamelist.h"
#include "SystemData.h"
#include "HttpReq.h"
#include "LocaleES.h"
#include "Log.h"
#include "scrapers/Scraper.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include <vector>

namespace Romm
{
#ifdef BATOCERA
	static std::string shellQuote(const std::string& s)
	{
		std::string q = "'";
		for (char c : s)
			q += (c == '\'') ? std::string("'\\''") : std::string(1, c);
		return q + "'";
	}

	// Runs a command, its output in output; its exit status (-1: not run)
	static int runCommand(const std::string& command, std::string& output)
	{
		FILE* pipe = popen((command + " 2>&1").c_str(), "r");
		if (pipe == nullptr)
			return -1;

		char buffer[512];
		while (fgets(buffer, sizeof(buffer), pipe) != nullptr)
			output += buffer;

		int status = pclose(pipe);
		return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
	}

	static std::string lastLine(const std::string& text)
	{
		std::string trimmed = Utils::String::trim(text);
		size_t eol = trimmed.rfind('\n');
		return eol == std::string::npos ? trimmed : trimmed.substr(eol + 1);
	}

	static const char* PS3_INSTALLER = "/usr/bin/batocera-romm-ps3-install";

	// PS3 PSN game: its files into <name>.rommpart/, then batocera-romm-ps3-install installs them
	// into RPCS3 and writes <name>.psn (RetroBat installs PSN games its own way)
	static bool downloadPsn(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel, std::string& error)
	{
		std::string staging = Utils::FileSystem::getParent(path) + "/" + Utils::FileSystem::getStem(path) + ".rommpart";
		Utils::FileSystem::deleteDirectoryFiles(staging, true);
		Utils::FileSystem::createDirectory(staging);

		long long total = 0;
		for (auto& part : remote.parts)
			total += part.size;

		long long done = 0;
		RommClient client(config);

		for (auto& part : remote.parts)
		{
			std::string dest = staging + "/" + part.path;
			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(dest));

			std::string query = "/api/roms/" + std::to_string(remote.romId) + "/content/" +
			    HttpReq::urlEncode(Utils::FileSystem::getFileName(part.path)) + "?file_ids=" + std::to_string(part.id);

			HttpResult res = client.download(query, dest, [&](int, long long bytes)
			    {
				if (progress != nullptr)
					progress(total > 0 ? (int)std::min(100LL, (done + bytes) * 100 / total) : -1, done + bytes); }, cancel);

			if (!res.ok() || !Utils::FileSystem::exists(dest, false))
			{
				if (res.cancelled)
					error = _("DOWNLOAD CANCELLED");
				else if (res.unauthorized())
					error = _("AUTHORIZATION REJECTED, PAIR THIS DEVICE AGAIN");
				else
					error = _("DOWNLOAD FAILED") + "\n" + errorDetail(res);

				Utils::FileSystem::deleteDirectoryFiles(staging, true);
				return false;
			}

			done += part.size;
		}

		if (progress != nullptr)
			progress(-2, done);   // installing

		std::string output;
		int status = runCommand(std::string(PS3_INSTALLER) + " install " + shellQuote(staging) + " " + shellQuote(path), output);
		LOG(LogInfo) << "RomM: " << PS3_INSTALLER << " " << path << ": " << Utils::String::trim(output);

		if (status != 0 || !Utils::FileSystem::exists(path, false))
		{
			error = _("INSTALLATION FAILED") + "\n" + lastLine(output);
			Utils::FileSystem::deleteDirectoryFiles(staging, true);
			return false;
		}

		return true;
	}
#endif

#ifdef BATOCERA
	// Disc game: its add-ons (updates, DLC, licenses) into <name>.rommaddons/, installed into RPCS3 by
	// batocera-romm-ps3-install. The game is playable without them: a failure is logged, not fatal.
	static void installPs3Addons(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel)
	{
		std::string staging = Utils::FileSystem::getParent(path) + "/" + Utils::FileSystem::getStem(path) + ".rommaddons";
		Utils::FileSystem::deleteDirectoryFiles(staging, true);
		Utils::FileSystem::createDirectory(staging);

		RommClient client(config);
		for (auto& part : remote.parts)
		{
			std::string dest = staging + "/" + part.path;
			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(dest));

			std::string query = "/api/roms/" + std::to_string(remote.romId) + "/content/" +
			    HttpReq::urlEncode(Utils::FileSystem::getFileName(part.path)) + "?file_ids=" + std::to_string(part.id);

			HttpResult res = client.download(query, dest, nullptr, cancel);
			if (!res.ok())
			{
				LOG(LogWarning) << "RomM: " << part.path << " not downloaded for " << path << " : " << errorDetail(res);
				Utils::FileSystem::deleteDirectoryFiles(staging, true);
				return;
			}
		}

		if (progress != nullptr)
			progress(-2, 0);   // installing

		std::string output;
		int status = runCommand(std::string(PS3_INSTALLER) + " install-addons " + shellQuote(staging), output);
		LOG(status == 0 ? LogInfo : LogWarning) << "RomM: " << PS3_INSTALLER << " install-addons " << path << ": " << Utils::String::trim(output);

		Utils::FileSystem::deleteDirectoryFiles(staging, true);
	}
#endif

#ifdef BATOCERA
	// <roms>/switch_update, where Batocera's Switch emulators look for updates and DLC
	static std::string switchUpdateDir(const std::string& gamePath)
	{
		return Utils::FileSystem::getParent(Utils::FileSystem::getParent(gamePath)) + "/switch_update";
	}

	// Switch: the game's updates and DLC into switch_update/update/ and switch_update/dlc/. A file
	// already there is kept. The game is playable without them: a failure is logged, not fatal.
	static void downloadSwitchAddons(const RemoteGame& remote, const std::string& path, const RommConfig& config,
	    const std::function<void(int, long long)>& progress, const std::atomic<bool>* cancel)
	{
		const std::string root = switchUpdateDir(path);

		long long done = remote.size;
		for (auto& part : remote.parts)
			done -= part.size;   // the base game, downloaded

		RommClient client(config);
		for (auto& part : remote.parts)
		{
			std::string dest = root + "/" + part.path;
			if (Utils::FileSystem::exists(dest, false))
			{
				done += part.size;
				continue;
			}

			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(dest));

			std::string query = "/api/roms/" + std::to_string(remote.romId) + "/content/" +
			    HttpReq::urlEncode(Utils::FileSystem::getFileName(part.path)) + "?file_ids=" + std::to_string(part.id);

			HttpResult res = client.download(query, dest, [&](int, long long bytes)
			    {
				if (progress != nullptr)
					progress(remote.size > 0 ? (int)std::min(100LL, (done + bytes) * 100 / remote.size) : -1, done + bytes); }, cancel);

			if (!res.ok())
			{
				LOG(LogWarning) << "RomM: " << part.path << " not downloaded for " << path << " : " << errorDetail(res);
				if (res.cancelled)
					return;
			}

			done += part.size;
		}
	}
#endif
}   // namespace Romm
