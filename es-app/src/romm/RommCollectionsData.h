#pragma once
#ifndef ES_APP_ROMM_ROMM_COLLECTIONS_DATA_H
#define ES_APP_ROMM_ROMM_COLLECTIONS_DATA_H

#include "utils/JsonDocument.h"

#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// What the collections of RomM are, without the server nor the files of ES

namespace Romm
{
	// A RomM collection (regular or smart), with its games already resolved to ES systems
	struct RommCollection
	{
		std::string key;   // "c<id>" regular, "s<id>" smart (ids of both kinds overlap)
		bool smart = false;
		bool favorite = false;   // the paired user's own favorites collection
		bool mine = true;        // owned by the paired user (others' public collections are listed too)
		std::string owner;       // owner_username
		std::string name;
		std::string updatedAt;
		std::vector<std::pair<std::string, std::string>> games;   // system, file name
	};

	// By number of game on the server: its system and the name of its file
	using CollectionGames = std::unordered_map<int, std::pair<std::string, std::string>>;

	// Adds the collections of an answer of the server, with the games that ES can show. user: the number of the paired
	// user, or -1 when it is not known
	void readCollections(const Utils::Json::Value& list, bool smart, long long user, const CollectionGames& games, std::vector<RommCollection>& collections);

	// Name shown in the menu and given to the ES collection: another user's collection gets its
	// owner's name, so that e.g. two "Favourites" do not look the same
	std::string collectionDisplayName(const RommCollection& collection);

	// Name usable as a file name and in the comma separated CollectionSystemsCustom setting
	std::string sanitizeCollectionName(const std::string& name);

	// The name of the ES collection: the first one that is free
	std::string freeCollectionName(const RommCollection& collection, const std::function<bool(const std::string& name)>& isTaken);
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_COLLECTIONS_DATA_H
