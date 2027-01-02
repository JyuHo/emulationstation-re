#pragma once
#ifndef ES_APP_ROMM_ROMM_SYNC_STORED_MEDIA_H
#define ES_APP_ROMM_ROMM_SYNC_STORED_MEDIA_H

#include "romm/RommSyncInternal.h"

#include <atomic>
#include <unordered_map>

namespace Romm
{
	// Asks RomM which media files it stores for the games of a page, a batch of ids at a time
	// (RommSyncStoredMedia.cpp). Servers without the endpoint (RomM before it, 404/405/422) turn it
	// off for the rest of the sync, as do three failures: the records then keep every recorded path.
	class StoredMediaFetcher
	{
	  public:
		explicit StoredMediaFetcher(RommClient& client)
		    : mClient(client) {}

		// False: unknown for this page (no endpoint, failure or cancel)
		bool fetch(const Utils::Json::Value& items, std::unordered_map<int, StoredMedia>& stored, const std::atomic<bool>& cancel);

	  private:
		RommClient& mClient;
		std::atomic<bool> mEndpoint{ true };
		std::atomic<int> mFailures{ 0 };
	};
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_SYNC_STORED_MEDIA_H
