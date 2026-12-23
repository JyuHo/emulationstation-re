#pragma once
#ifndef ES_CORE_UTILS_JSON_LOOSE_H
#define ES_CORE_UTILS_JSON_LOOSE_H

// Some web sites give numbers as texts, and texts as numbers. These functions accept both.

#include "utils/JsonValue.h"
#include "utils/StringUtil.h"

#include <string>
#include <utility>

namespace Utils
{
	namespace Json
	{
		// 0 for anything else, and for a number that an int cannot hold
		inline int looseInt(const Value& value)
		{
			if (value.isText())
				return String::toInteger(value.text());

			const int64_t number = value.integer();
			return std::in_range<int>(number) ? static_cast<int>(number) : 0;
		}

		// Empty for anything else, and for a number that is not whole
		inline std::string looseText(const Value& value)
		{
			return value.isInteger() ? std::to_string(value.integer()) : value.text();
		}
	}   // namespace Json
}   // namespace Utils

#endif   // ES_CORE_UTILS_JSON_LOOSE_H
