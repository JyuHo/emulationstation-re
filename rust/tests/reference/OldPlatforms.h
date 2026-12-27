#pragma once
#ifndef ES_REFERENCE_OLD_PLATFORMS_H
#define ES_REFERENCE_OLD_PLATFORMS_H

#include "PlatformId.h"

#include <map>
#include <set>
#include <string>
#include <utility>

// The C++ tables that es-utils/src/platforms.rs and platform_services.rs replaced.
namespace OldPlatforms
{
	using PlatformIds::PlatformId;

	const std::map<std::string, PlatformId>& names();
	const std::map<unsigned short, std::pair<std::string, std::string>>& arcadeSystems();
	const std::map<PlatformId, std::string>& igdb();
	const std::map<PlatformId, std::string>& hfsDB();
	const std::map<PlatformId, std::string>& gamesDB();
	const std::map<PlatformId, unsigned short>& screenScraper();
	const std::map<PlatformId, unsigned short>& consoles();
	const std::set<unsigned short>& consolesWithMd5();
}   // namespace OldPlatforms

#endif   // ES_REFERENCE_OLD_PLATFORMS_H
