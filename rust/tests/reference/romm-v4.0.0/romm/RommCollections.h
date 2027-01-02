#pragma once
#ifndef ES_APP_ROMM_ROMM_COLLECTIONS_H
#define ES_APP_ROMM_ROMM_COLLECTIONS_H

#include "romm/RommCollectionsData.h"

#include <map>
#include <string>
#include <vector>

namespace Romm
{
	struct RommConfig;

	// <server cache>/collections.xml, written by the sync
	std::string getCollectionsSnapshotPath(const std::string& baseUrl);
	bool readCollectionsSnapshot(const std::string& path, std::vector<RommCollection>& collections);
	bool writeCollectionsSnapshot(const std::string& path, const std::vector<RommCollection>& collections);

	// Turns the selected RomM collections into ES custom collections (custom-<name>.cfg + CollectionSystemsCustom),
	// and removes the ones that are no longer selected. Must run before ES loads its collections.
	// active = false removes every RomM collection (RomM disabled, not paired, no library yet).
	// systemPaths : ES system name -> rom folder, normalized like SystemData does.
	void applyEsCollections(const RommConfig& config, bool active, const std::map<std::string, std::string>& systemPaths);
}   // namespace Romm

#endif
