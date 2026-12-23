#pragma once
#ifndef ES_APP_UTILS_JSON_MEMBER_H
#define ES_APP_UTILS_JSON_MEMBER_H

// Reads the members of a JSON value that comes from a server or from a file the player can change.
// rapidjson stops the program, or reads anywhere in memory, when a value does not have the expected
// type: these functions give a null value, an empty text or an empty list instead.

#include <rapidjson/document.h>

#include <string>

namespace Utils::Json
{
	// The member of an object. Null when it is not there, or when the value is not an object.
	inline const rapidjson::Value& member(const rapidjson::Value& object, const char* name)
	{
		static const rapidjson::Value null;
		if (!object.IsObject())
			return null;

		auto it = object.FindMember(name);
		return it == object.MemberEnd() ? null : it->value;
	}

	// The text of a value, up to its first zero as GetString() gives it. Empty when it is not a text.
	inline std::string text(const rapidjson::Value& value)
	{
		return value.IsString() ? value.GetString() : "";
	}

	inline std::string text(const rapidjson::Value& object, const char* name)
	{
		return text(member(object, name));
	}

	// The value itself when it is an array, else an empty array: for the loops
	inline const rapidjson::Value& array(const rapidjson::Value& value)
	{
		static const rapidjson::Value empty(rapidjson::kArrayType);
		return value.IsArray() ? value : empty;
	}

	// The value itself when it is an object, else an empty object: for the loops
	inline const rapidjson::Value& object(const rapidjson::Value& value)
	{
		static const rapidjson::Value empty(rapidjson::kObjectType);
		return value.IsObject() ? value : empty;
	}
}   // namespace Utils::Json

#endif   // ES_APP_UTILS_JSON_MEMBER_H
