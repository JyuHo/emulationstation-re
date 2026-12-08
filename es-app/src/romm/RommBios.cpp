#include "romm/RommBios.h"

// RomM firmware support: stores the server's firmware catalogue in a small XML snapshot, compares
// it with the files in the BIOS folder, and downloads the missing entries through the RomM client.
// The snapshot is written atomically, destinations are kept inside the BIOS folder, and the
// download loop honors cancellation and reports progress per file. The launch check remembers the
// game it already inspected so a re-entered launch does not repeat the missing-file scan.

#include "romm/RommClient.h"
#include "romm/RommConfig.h"

#include "ApiSystem.h"
#include "FileData.h"
#include "HttpReq.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <pugixml.hpp>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace Romm
{
	std::string getFirmwareSnapshotPath(const std::string& baseUrl)
	{
		return getServerCacheDir(baseUrl) + "/firmware.xml";
	}

	bool writeFirmwareSnapshot(const std::string& path, const std::vector<FirmwareRecord>& firmware)
	{
		pugi::xml_document doc;
		pugi::xml_node root = doc.append_child("rommFirmware");
		root.append_attribute("version").set_value(1);

		for (auto& f : firmware)
		{
			pugi::xml_node node = root.append_child("firmware");
			node.append_attribute("id").set_value(f.id);
			node.append_attribute("platform").set_value(f.platformId);
			node.append_attribute("system").set_value(f.system.c_str());
			node.append_attribute("file").set_value(f.fileName.c_str());
			node.append_attribute("md5").set_value(f.md5.c_str());
			node.append_attribute("size").set_value(std::to_string(f.size).c_str());
		}

		std::string tmp = path + ".tmp";
		if (!doc.save_file(tmp.c_str(), "\t", pugi::format_default, pugi::encoding_utf8))
		{
			Utils::FileSystem::removeFile(tmp);
			return false;
		}

		if (!Utils::FileSystem::renameFile(tmp, path, true))
		{
			Utils::FileSystem::removeFile(tmp);
			return false;
		}

		return true;
	}

	bool readFirmwareSnapshot(const std::string& path, std::vector<FirmwareRecord>& firmware)
	{
		if (!Utils::FileSystem::exists(path, false))
			return false;

		pugi::xml_document doc;
		if (!doc.load_file(path.c_str()))
			return false;

		for (pugi::xml_node node = doc.child("rommFirmware").child("firmware"); node; node = node.next_sibling("firmware"))
		{
			FirmwareRecord f;
			f.id = node.attribute("id").as_int();
			f.platformId = node.attribute("platform").as_int();
			f.system = node.attribute("system").as_string();
			f.fileName = node.attribute("file").as_string();
			f.md5 = node.attribute("md5").as_string();
			f.size = node.attribute("size").as_llong();

			if (f.id > 0 && !f.fileName.empty())
				firmware.push_back(f);
		}

		return true;
	}

	std::vector<MissingBios> findMissingBios(const std::string& system)
	{
		std::string cmd = "batocera-systems";
		if (!system.empty())
			cmd += " --filter " + Utils::String::shellQuote(system);

		std::vector<std::string> lines;

#ifdef WIN32
		FILE* pipe = _popen(cmd.c_str(), "r");
#else
		FILE* pipe = popen(cmd.c_str(), "r");
#endif
		if (pipe == nullptr)
			return std::vector<MissingBios>();

		char buffer[1024];
		while (fgets(buffer, sizeof(buffer), pipe) != nullptr)
		{
			std::string line = buffer;
			while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
				line.pop_back();

			lines.push_back(line);
		}

#ifdef WIN32
		_pclose(pipe);
#else
		pclose(pipe);
#endif

		std::vector<MissingBios> missing = parseBiosReport(lines);

		// --filter matches by substring (snes also matches snes-msu1...): keep the exact system, as ES does
		if (!system.empty())
		{
			std::vector<MissingBios> exact;
			for (auto& m : missing)
				if (m.system == system)
					exact.push_back(m);

			return exact;
		}

		return missing;
	}

	std::vector<MissingBios> missingFirmwareForSystem(const std::string& system)
	{
		RommConfig config = RommConfig::load();
		std::vector<FirmwareRecord> firmware;
		readFirmwareSnapshot(getFirmwareSnapshotPath(config.baseUrl()), firmware);

		std::vector<MissingBios> missing;
		for (auto& f : firmware)
		{
			if (!system.empty() && f.system != system)
				continue;

			std::string name = Utils::FileSystem::getFileName(f.fileName);
			if (name.empty() || Utils::FileSystem::exists(Paths::getBiosPath() + "/" + name, false))
				continue;

			MissingBios m;
			m.system = f.system;
			m.path = "bios/" + name;
			if (!f.md5.empty())
				m.md5s.push_back(Utils::String::toLower(f.md5));
			missing.push_back(m);
		}

		return missing;
	}

	// batocera-systems returns paths under /userdata (bios/...). On ES-RE the BIOS folder is
	// $XDG_DATA_HOME/emulationstation/bios, so strip that prefix and never escape it.
	static std::string biosDestination(const std::string& path)
	{
		std::string relative = Utils::String::replace(path, "\\", "/");

		if (Utils::String::startsWith(relative, "/userdata/bios/"))
			relative = relative.substr(strlen("/userdata/bios/"));
		else if (Utils::String::startsWith(relative, "bios/"))
			relative = relative.substr(5);

		if (relative.empty() || relative[0] == '/' || relative.find("..") != std::string::npos)
			return "";

		return Utils::FileSystem::getGenericPath(Paths::getBiosPath() + "/" + relative);
	}

	static BiosDownloadResult downloadFirmware(const std::vector<FirmwareRecord>& firmware, bool onlyMissing,
	    const std::vector<MissingBios>* missing, const std::function<void(const std::string& file)>& progress,
	    const std::atomic<bool>* cancel)
	{
		BiosDownloadResult result;
		RommConfig config = RommConfig::load();
		if (!config.isUsable() || firmware.empty())
		{
			result.notAvailable = missing == nullptr ? (int)firmware.size() : (int)missing->size();
			return result;
		}

		RommClient client(config);

		if (!onlyMissing)
		{
			for (auto& f : firmware)
			{
				if (cancel != nullptr && cancel->load())
					break;

				std::string name = Utils::FileSystem::getFileName(f.fileName);
				if (name.empty() || name == "." || name == "..")
				{
					result.failed++;
					continue;
				}

				std::string dest = Utils::FileSystem::getGenericPath(Paths::getBiosPath() + "/" + name);
				if (Utils::FileSystem::exists(dest, false))
					continue;

				if (progress != nullptr)
					progress(name);

				Utils::FileSystem::createDirectory(Paths::getBiosPath());

				std::string query = "/api/firmware/" + std::to_string(f.id) + "/content/" + HttpReq::urlEncode(f.fileName);
				HttpResult res = client.download(query, dest, nullptr, cancel);

				if (res.ok() && Utils::FileSystem::exists(dest, false))
				{
					LOG(LogInfo) << "RomM: firmware downloaded " << name << " (firmware " << f.id << ")";
					result.downloaded++;
				}
				else if (!res.cancelled)
				{
					LOG(LogWarning) << "RomM: firmware download failed " << name << " : " << errorDetail(res);
					result.failed++;
				}
			}

			Utils::FileSystem::FileSystemCache::reset();
			return result;
		}

		for (auto& m : *missing)
		{
			if (cancel != nullptr && cancel->load())
				break;

			std::string dest = biosDestination(m.path);
			if (dest.empty())
			{
				result.failed++;
				continue;
			}

			const FirmwareRecord* f = matchFirmware(m, firmware);
			if (f == nullptr)
			{
				result.notAvailable++;
				continue;
			}

			// Another entry of the same run may have brought it already (zipped BIOS listed several times)
			if (Utils::FileSystem::exists(dest, false))
				continue;

			if (progress != nullptr)
				progress(m.path);

			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(dest));

			std::string query = "/api/firmware/" + std::to_string(f->id) + "/content/" + HttpReq::urlEncode(f->fileName);
			HttpResult res = client.download(query, dest, nullptr, cancel);

			if (res.ok() && Utils::FileSystem::exists(dest, false))
			{
				LOG(LogInfo) << "RomM: BIOS downloaded " << m.path << " (firmware " << f->id << ")";
				result.downloaded++;
			}
			else if (!res.cancelled)
			{
				LOG(LogWarning) << "RomM: BIOS download failed " << m.path << " : " << errorDetail(res);
				result.failed++;
			}
		}

		Utils::FileSystem::FileSystemCache::reset();
		return result;
	}

	BiosDownloadResult downloadMissingBios(const std::vector<MissingBios>& missing,
	    const std::function<void(const std::string& file)>& progress, const std::atomic<bool>* cancel)
	{
		RommConfig config = RommConfig::load();
		std::vector<FirmwareRecord> firmware;
		readFirmwareSnapshot(getFirmwareSnapshotPath(config.baseUrl()), firmware);

		return downloadFirmware(firmware, true, &missing, progress, cancel);
	}

	BiosDownloadResult downloadAllFirmware(
	    const std::function<void(const std::string& file)>& progress, const std::atomic<bool>* cancel)
	{
		RommConfig config = RommConfig::load();
		std::vector<FirmwareRecord> firmware;
		readFirmwareSnapshot(getFirmwareSnapshotPath(config.baseUrl()), firmware);

		return downloadFirmware(firmware, false, nullptr, progress, cancel);
	}

	size_t firmwareCount()
	{
		RommConfig config = RommConfig::load();
		std::vector<FirmwareRecord> firmware;
		if (!readFirmwareSnapshot(getFirmwareSnapshotPath(config.baseUrl()), firmware))
			return 0;

		return firmware.size();
	}

	// The launch is re-entered once the check is done: remember the game so the second pass skips it
	static std::mutex sCheckedMutex;
	static std::string sCheckedPath;

	void markBiosChecked(FileData* game)
	{
		std::unique_lock<std::mutex> lock(sCheckedMutex);
		sCheckedPath = game != nullptr ? game->getSourceFileData()->getPath() : "";
	}

	bool shouldCheckBiosAtLaunch(FileData* game)
	{
		if (game == nullptr || game->getType() != GAME)
			return false;

		{
			std::unique_lock<std::mutex> lock(sCheckedMutex);
			if (!sCheckedPath.empty() && sCheckedPath == game->getSourceFileData()->getPath())
			{
				sCheckedPath.clear();
				return false;
			}
		}

		if (!Settings::getInstance()->getBool("CheckBiosesAtLaunch"))
			return false;

		RommConfig config = RommConfig::load();
		if (!config.isUsable())
			return false;

		std::string system = game->getSourceFileData()->getSystem()->getName();

		if (!ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::BIOSINFORMATION))
			return !missingFirmwareForSystem(system).empty();

		std::vector<FirmwareRecord> firmware;
		readFirmwareSnapshot(getFirmwareSnapshotPath(config.baseUrl()), firmware);
		return !firmware.empty();
	}
}   // namespace Romm
