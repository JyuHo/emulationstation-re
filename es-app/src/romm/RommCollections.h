#pragma once
#ifndef ES_APP_ROMM_ROMM_COLLECTIONS_H
#define ES_APP_ROMM_ROMM_COLLECTIONS_H

#include "es_rust_text.h"
#include "romm/RommCollectionsData.h"

#include <string>
#include <vector>

namespace Romm
{
	// The collections of the server, which the synchronization keeps
	std::string getCollectionsSnapshotPath(const std::string& baseUrl);
	bool readCollectionsSnapshot(const std::string& path, std::vector<RommCollection>& collections);

	// For Romm::host(): the collections of ES that the player made, where the ones of the server are added
	void collectionsFolder(void* out, EsAppend append) noexcept;
	void shownCollections(void* out, EsAppend append) noexcept;
	void showCollections(EsText names) noexcept;
	void gameLine(EsText path, void* out, EsAppend append) noexcept;   // as their files tell a game
}   // namespace Romm

#endif
