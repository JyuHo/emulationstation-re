#pragma once
#ifndef ES_APP_ROMM_ROMM_BIOS_H
#define ES_APP_ROMM_ROMM_BIOS_H

#include "romm/RommBiosData.h"

#include <atomic>
#include <functional>
#include <string>
#include <vector>

class FileData;

namespace Romm
{
	// <server cache>/firmware.xml, written by the sync
	std::string getFirmwareSnapshotPath(const std::string& baseUrl);
	bool readFirmwareSnapshot(const std::string& path, std::vector<FirmwareRecord>& firmware);
	bool writeFirmwareSnapshot(const std::string& path, const std::vector<FirmwareRecord>& firmware);

	// Runs batocera-systems (all systems, or --filter system and then keeps that exact system)
	std::vector<MissingBios> findMissingBios(const std::string& system = "");

	// Fallback when batocera-systems is unavailable: the RomM firmware of a system that is not in
	// the ES-RE BIOS folder (all systems when system is empty).
	std::vector<MissingBios> missingFirmwareForSystem(const std::string& system = "");

	struct BiosDownloadResult
	{
		int downloaded = 0;
		int notAvailable = 0;
		int failed = 0;
	};

	// Worker thread: downloads the RomM copies of the missing files into the ES-RE BIOS folder.
	BiosDownloadResult downloadMissingBios(const std::vector<MissingBios>& missing,
	    const std::function<void(const std::string& file)>& progress = nullptr, const std::atomic<bool>* cancel = nullptr);

	// Worker thread: downloads every firmware file RomM offers into the ES-RE BIOS folder.
	BiosDownloadResult downloadAllFirmware(
	    const std::function<void(const std::string& file)>& progress = nullptr, const std::atomic<bool>* cancel = nullptr);

	// Number of firmware files in the last synchronization.
	size_t firmwareCount();

	// Launch-time check: RomM usable, CHECK BIOS FILES BEFORE RUNNING A GAME on, batocera-systems present,
	// and RomM has firmware. False right after the check was done for this game (see markBiosChecked).
	bool shouldCheckBiosAtLaunch(FileData* game);
	void markBiosChecked(FileData* game);
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_BIOS_H
