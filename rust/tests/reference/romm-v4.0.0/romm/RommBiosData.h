#pragma once
#ifndef ES_APP_ROMM_ROMM_BIOS_DATA_H
#define ES_APP_ROMM_ROMM_BIOS_DATA_H

#include <string>
#include <vector>

namespace Romm
{
	// A firmware file stored in RomM
	struct FirmwareRecord
	{
		int id = 0;
		int platformId = 0;
		std::string system;   // ES system of its RomM platform ("" when unmapped)
		std::string fileName;
		std::string md5;   // lowercase
		long long size = 0;
	};

	// A BIOS file reported MISSING by batocera-systems
	struct MissingBios
	{
		std::string system;
		std::string path;                // relative to the BIOS folder, e.g. "bios/5200.rom" or "5200.rom"
		std::vector<std::string> md5s;   // expected checksums (lowercase), empty when any file will do
	};

	// Parses the output of batocera-systems ("> system" headers, then "STATUS md5[ or md5...]|- path" lines).
	// Only MISSING files are returned: UNTESTED means the file exists with another checksum, it is never replaced.
	std::vector<MissingBios> parseBiosReport(const std::vector<std::string>& lines);

	// The RomM firmware to use for a missing file, or nullptr.
	// With expected checksums: any RomM firmware with one of them (the content is what matters).
	// Without: a firmware with the same file name, on a RomM platform mapped to the same system.
	const FirmwareRecord* matchFirmware(const MissingBios& missing, const std::vector<FirmwareRecord>& firmware);
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_BIOS_DATA_H
