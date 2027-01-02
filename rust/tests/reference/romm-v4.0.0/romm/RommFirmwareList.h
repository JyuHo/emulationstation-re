#pragma once
#ifndef ES_APP_ROMM_ROMM_FIRMWARE_LIST_H
#define ES_APP_ROMM_ROMM_FIRMWARE_LIST_H

#include "romm/RommBiosData.h"
#include "utils/JsonDocument.h"

#include <map>
#include <string>
#include <vector>

namespace Romm
{
	// The firmware files of an answer of the server. mapping: the ES system of each RomM platform
	std::vector<FirmwareRecord> readFirmware(const Utils::Json::Value& list, const std::map<int, std::string>& mapping);
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_FIRMWARE_LIST_H
