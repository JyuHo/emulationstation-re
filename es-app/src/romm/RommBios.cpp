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

		struct DownloadStep
		{
			uint8_t kind = 0;
			size_t source = 0;
			std::string destination;
			std::string display;
		};

		void addDownloadStep(void* out, uint8_t kind, size_t source, EsText destination, EsText display)
		{
			static_cast<std::vector<DownloadStep>*>(out)->push_back(
			    DownloadStep{ kind, source, Utils::RustText::text(destination), Utils::RustText::text(display) });
		}

		void addMissingBios(void* out, const EsRommMissing* missing)
		{
			auto& list = *static_cast<std::vector<MissingBios>*>(out);
			MissingBios item;
			item.system = Utils::RustText::text(missing->system);
			item.path = Utils::RustText::text(missing->path);
			item.md5s = Utils::RustText::texts(missing->md5s);
			list.push_back(std::move(item));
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

		// --filter matches by substring (snes also matches snes-msu1...): keep the exact system, as ES does
		const std::vector<EsText> lineViews = Utils::RustText::views(lines);
		std::vector<MissingBios> missing;
		es_romm_bios_report_for_system({ lineViews.data(), lineViews.size() }, Utils::RustText::view(system), &missing, addMissingBios);
		return missing;
	}

	std::vector<MissingBios> missingFirmwareForSystem(const std::string& system)
	{
		RommConfig config = RommConfig::load();
		std::vector<MissingBios> missing;
		es_romm_bios_missing_from_snapshot(Utils::RustText::view(getFirmwareSnapshotPath(config.baseUrl())),
		    Utils::RustText::view(system), Utils::RustText::view(Paths::getBiosPath()), firmwareFileExists, &missing, addMissingBios);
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
		RommConfig config = RommConfig::load();

		std::vector<EsRommFirmwareSource> sources;
		sources.reserve(firmware.size());
		for (const auto& f : firmware)
			sources.push_back({ f.id, Utils::RustText::view(f.system), Utils::RustText::view(f.fileName), Utils::RustText::view(f.md5) });

		std::vector<std::vector<EsText>> md5Texts(missing != nullptr ? missing->size() : 0);
		std::vector<EsRommMissing> missingNative(missing != nullptr ? missing->size() : 0);
		if (missing != nullptr)
		{
			for (size_t i = 0; i < missing->size(); i++)
			{
				const MissingBios& m = (*missing)[i];
				for (const auto& md5 : m.md5s)
					md5Texts[i].push_back(Utils::RustText::view(md5));
				missingNative[i] = { Utils::RustText::view(m.system), Utils::RustText::view(m.path),
					{ md5Texts[i].data(), md5Texts[i].size() } };
			}
		}

		EsRommBiosPlanCounts counts{};
		std::vector<DownloadStep> steps;
		es_romm_bios_download_plan(config.isUsable(), sources.data(), sources.size(), onlyMissing, missingNative.data(),
		    missingNative.size(), Utils::RustText::view(Paths::getBiosPath()), firmwareFileExists, &steps, addDownloadStep, &counts);

		BiosDownloadResult result;
		result.notAvailable = static_cast<int>(counts.unavailable);
		if (!config.isUsable() || firmware.empty())
			return result;

		RommClient client(config);
		for (const DownloadStep& step : steps)
		{
			if (cancel != nullptr && cancel->load())
				break;

			if (step.kind == 1)
			{
				result.failed++;
				continue;
			}
			if (step.kind == 2)
			{
				result.notAvailable++;
				continue;
			}

			// Another entry of the same run may have brought it already (zipped BIOS listed several times)
			if (Utils::FileSystem::exists(step.destination, false))
				continue;

			const FirmwareRecord& f = firmware[step.source];
			if (progress != nullptr)
				progress(step.display);

			const std::string& dest = step.destination;
			Utils::FileSystem::createDirectory(Utils::FileSystem::getParent(dest));

			std::string query;
			es_romm_firmware_request(f.id, Utils::RustText::view(f.fileName), &query, Utils::RustText::append);
			HttpResult res = client.download(query, dest, nullptr, cancel);

			if (res.ok() && Utils::FileSystem::exists(dest, false))
			{
				LOG(LogInfo) << "RomM: " << (onlyMissing ? "BIOS" : "firmware") << " downloaded " << step.display
				             << " (firmware " << f.id << ")";
				result.downloaded++;
			}
			else if (!res.cancelled)
			{
				LOG(LogWarning) << "RomM: " << (onlyMissing ? "BIOS" : "firmware") << " download failed " << step.display
				                << " : " << errorDetail(res);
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
	void markBiosChecked(FileData* game)
	{
		const std::string path = game != nullptr ? game->getSourceFileData()->getPath() : "";
		es_romm_bios_mark_launch_checked(Utils::RustText::view(path));
	}

	bool shouldCheckBiosAtLaunch(FileData* game)
	{
		if (game == nullptr || game->getType() != GAME)
			return false;

		const std::string gamePath = game->getSourceFileData()->getPath();
		if (es_romm_bios_consume_launch_checked(Utils::RustText::view(gamePath)))
			return false;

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
