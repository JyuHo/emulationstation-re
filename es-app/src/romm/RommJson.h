#pragma once
#ifndef ES_APP_ROMM_ROMM_JSON_H
#define ES_APP_ROMM_ROMM_JSON_H

#include "utils/JsonValue.h"

#include <string>

namespace Romm
{
	// The fields of the answers of RomM. A field that is missing, null or of another type gives the
	// default, and so does any field of a value that is not an object.
	namespace Json
	{
		std::string str(const Utils::Json::Value& obj, const char* key);

		// Without its decimals; the default when a long long cannot hold it
		long long integer(const Utils::Json::Value& obj, const char* key, long long def = 0);

		// Same, for the ids and the counts
		int smallInteger(const Utils::Json::Value& obj, const char* key, int def = 0);

		double number(const Utils::Json::Value& obj, const char* key, double def = 0);
		bool boolean(const Utils::Json::Value& obj, const char* key, bool def = false);

		// The texts of an array
		std::string join(const Utils::Json::Value& obj, const char* key, const std::string& separator = ", ");

		// The first text of an array, empty when it starts with something else
		std::string first(const Utils::Json::Value& obj, const char* key);

		// A text to write between quotes in a request
		std::string escape(const std::string& s);
	}   // namespace Json
}   // namespace Romm

#endif   // ES_APP_ROMM_ROMM_JSON_H
