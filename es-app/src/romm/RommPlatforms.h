#pragma once
#ifndef ES_APP_ROMM_ROMM_PLATFORMS_H
#define ES_APP_ROMM_ROMM_PLATFORMS_H

#include <map>
#include <set>
#include <string>

namespace Romm
{
	// Picks the ES system for a RomM platform, among the systems defined in es_systems.
	// Order: the server's platform binding for the fs_slug, fs_slug used as a system name, Grout's table for
	// the platform slug, the same table for the fs_slug, then slug used as a system name.
	// Returns "" when nothing matches.
	std::string mapPlatformToSystem(const std::string& slug, const std::string& fsSlug,
	    const std::map<std::string, std::string>& platformsBinding, const std::set<std::string>& esSystems);
}   // namespace Romm

#endif
