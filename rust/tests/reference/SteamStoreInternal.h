#pragma once
#ifndef ES_RUST_REFERENCE_STEAM_STORE_INTERNAL_H
#define ES_RUST_REFERENCE_STEAM_STORE_INTERNAL_H

// Shared by the files that read the Steam store answers. The accessors never fail: a missing member
// or a wrong type gives a null value, an empty text or the fallback.

#include "SteamStoreData.h"

#include <rapidjson/document.h>

#include <string>

namespace OldSteamStoreDetail
{
	inline const rapidjson::Value& member(const rapidjson::Value& object, const char* name)
	{
		static const rapidjson::Value null;
		if (!object.IsObject())
			return null;

		auto it = object.FindMember(name);
		return it == object.MemberEnd() ? null : it->value;
	}

	inline std::string text(const rapidjson::Value& object, const char* name)
	{
		const rapidjson::Value& value = member(object, name);
		return value.IsString() ? std::string(value.GetString(), value.GetStringLength()) : std::string();
	}

	inline int number(const rapidjson::Value& object, const char* name, int fallback)
	{
		const rapidjson::Value& value = member(object, name);
		return value.IsInt() ? value.GetInt() : fallback;
	}

	inline const rapidjson::Value* firstOf(const rapidjson::Value& array)
	{
		return array.IsArray() && !array.Empty() ? &array[0] : nullptr;
	}

	// Genre names of resources/genres.xml for the player tags of a game.
	std::string genres(const rapidjson::Value& tagIds);

	// Fills in the addresses of the pictures and of the clip.
	void readMedia(const rapidjson::Value& item, OldSteamStore::Game& game);
}   // namespace OldSteamStoreDetail

#endif   // ES_RUST_REFERENCE_STEAM_STORE_INTERNAL_H
