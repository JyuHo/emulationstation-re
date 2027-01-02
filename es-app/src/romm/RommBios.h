#pragma once
#ifndef ES_APP_ROMM_ROMM_BIOS_H
#define ES_APP_ROMM_ROMM_BIOS_H

#include <cstddef>
#include <functional>
#include <string>

class FileData;

// The BIOS files of the server. They go in the BIOS folder of ES-RE: rust/es-utils/src/romm_bios_files.rs
namespace Romm
{
	struct BiosDownloadResult
	{
		int downloaded = 0;
		int notAvailable = 0;
		int failed = 0;
	};

	using BiosProgress = std::function<void(const std::string& file)>;

	// batocera-systems is there, to tell the missing files. Without it, they are the ones of the server that are not here
	bool hasBiosReport();

	// Worker thread: downloads the missing files of a system, or of all of them when it is empty.
	BiosDownloadResult downloadMissingBios(const std::string& system, bool hasReport, const BiosProgress& progress);

	// Worker thread: downloads every firmware file RomM offers.
	BiosDownloadResult downloadAllFirmware(const BiosProgress& progress);

	// Number of firmware files in the last synchronization.
	size_t firmwareCount();

	// Launch-time check: RomM usable, CHECK BIOS FILES BEFORE RUNNING A GAME on, and RomM has firmware. False right after
	// the check was done for this game (see markBiosChecked).
	bool shouldCheckBiosAtLaunch(FileData* game);
	void markBiosChecked(FileData* game);
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_BIOS_H
