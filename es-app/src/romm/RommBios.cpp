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
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

#include <cstdio>
#include <cstring>
#include <mutex>

namespace Romm
{
	namespace
	{
		std::vector<EsRommFirmwareRecord> firmwareRecords(const std::vector<FirmwareRecord>& firmware)
		{
			using Utils::RustText::view;
			std::vector<EsRommFirmwareRecord> records;
			records.reserve(firmware.size());
			for (const auto& f : firmware)
				records.push_back({ f.id, f.platformId, view(f.system), view(f.fileName), view(f.md5), f.size });
			return records;
		}

		bool firmwareFileExists(EsText path) noexcept
		{
			return Utils::FileSystem::exists(Utils::RustText::text(path), false);
		}
	}   // namespace

	std::string getFirmwareSnapshotPath(const std::string& baseUrl)
	{
		return getServerCacheDir(baseUrl) + "/firmware.xml";
	}

	bool writeFirmwareSnapshot(const std::string& path, const std::vector<FirmwareRecord>& firmware)
	{
		const std::vector<EsRommFirmwareRecord> records = firmwareRecords(firmware);
		return es_romm_firmware_write(Utils::RustText::view(path), records.data(), records.size());
	}

	bool readFirmwareSnapshot(const std::string& path, std::vector<FirmwareRecord>& firmware)
	{
		using Utils::RustText::text;
		using Utils::RustText::view;
		return es_romm_firmware_read(view(path), &firmware, [](void* out, const EsRommFirmwareRecord* record)
		    {
			    auto& list = *static_cast<std::vector<FirmwareRecord>*>(out);
			    FirmwareRecord f;
			    f.id = record->id;
			    f.platformId = record->platformId;
			    f.system = text(record->system);
			    f.fileName = text(record->fileName);
			    f.md5 = text(record->md5);
			    f.size = record->size;
			    list.push_back(std::move(f)); });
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
		using Utils::RustText::text;
		using Utils::RustText::view;
		RommConfig config = RommConfig::load();
		std::vector<FirmwareRecord> firmware;
		readFirmwareSnapshot(getFirmwareSnapshotPath(config.baseUrl()), firmware);

		const std::vector<EsRommFirmwareRecord> records = firmwareRecords(firmware);
		const std::string bios = Paths::getBiosPath();
		std::vector<MissingBios> missing;
		es_romm_bios_missing(records.data(), records.size(), view(system), view(bios), firmwareFileExists, &missing, [](void* out, const EsRommMissing* m)
		    {
			    auto& list = *static_cast<std::vector<MissingBios>*>(out);
			    MissingBios item;
			    item.system = text(m->system);
			    item.path = text(m->path);
			    item.md5s = Utils::RustText::texts(m->md5s);
			    list.push_back(std::move(item)); });
		return missing;
	}

	// batocera-systems returns paths under /userdata (bios/...). On ES-RE the BIOS folder is
	// $XDG_DATA_HOME/emulationstation/bios, so strip that prefix and never escape it.
	static std::string biosDestination(const std::string& path)
	{
		std::string out;
		es_romm_bios_destination(Utils::RustText::view(path), Utils::RustText::view(Paths::getBiosPath()), &out, Utils::RustText::append);
		return out;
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

				std::string query;
				es_romm_firmware_request(f.id, Utils::RustText::view(f.fileName), &query, Utils::RustText::append);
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

			std::string query;
			es_romm_firmware_request(f->id, Utils::RustText::view(f->fileName), &query, Utils::RustText::append);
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
