#pragma once
#ifndef ES_REFERENCE_ROMM_SAVES_H
#define ES_REFERENCE_ROMM_SAVES_H

#include "romm/RommBiosData.h"

#include <string>
#include <utility>
#include <vector>

// The C++ code that es-utils/src/romm_bios.rs, romm_saves.rs and romm_sessions.rs replaced.
namespace old_romm
{
	using Romm::FirmwareRecord;
	using Romm::MissingBios;

	struct SaveRule
	{
		const char* emulator;
		const char* folder;                    // under the saves path
		std::vector<std::string> extensions;   // <rom stem><ext>
		bool folderSave;                       // <folder>/<rom stem>/
	};

	struct Session
	{
		int romId = 0;
		long long start = 0;   // seconds since epoch, UTC
		long long end = 0;
	};

	std::vector<MissingBios> parseBiosReport(const std::vector<std::string>& lines);
	const FirmwareRecord* matchFirmware(const MissingBios& missing, const std::vector<FirmwareRecord>& firmware);

	const std::vector<SaveRule>& saveRules();
	std::string slotText(const std::string& pattern, const std::string& romName, const std::string& slot);
	std::string libretroCoreName(const std::string& core);
	std::string singleName(const std::string& stem, const std::vector<std::string>& extensions, bool isFolder, const std::string& serverFileName);
	std::string memberName(const std::string& stem, const std::vector<std::string>& extensions, bool isFolder, const std::string& name);
	bool writeZip(const std::vector<std::pair<std::string, std::string>>& members, std::string& bytes);

	std::vector<Session> readSessions(const std::string& text);
	std::string sessionsBody(const std::vector<Session>& queue);
}   // namespace old_romm

#endif   // ES_REFERENCE_ROMM_SAVES_H
