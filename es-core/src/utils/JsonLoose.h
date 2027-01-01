#pragma once
#ifndef ES_CORE_UTILS_JSON_LOOSE_H
#define ES_CORE_UTILS_JSON_LOOSE_H

// Some web sites give numbers as texts, and texts as numbers: looseInt and looseText accept both.

#include "es_rust_core_helpers.h"
#include "utils/JsonValue.h"
#include "utils/RustText.h"

#include <string>

namespace Utils
{
	namespace Json
	{
		// 0 for what is not a whole number that an int can hold
		inline int smallInteger(const Value& value)
		{
			return es_core_json_small_integer(value.document(), value.index());
		}

		// 0 for anything else, and for a number that an int cannot hold
		inline int looseInt(const Value& value)
		{
			return es_core_json_loose_integer(value.document(), value.index());
		}

		// Empty for anything else, and for a number that is not whole
		inline std::string looseText(const Value& value)
		{
			std::string text;
			es_core_json_loose_text(value.document(), value.index(), &text, Utils::RustText::append);
			return text;
		}
	}   // namespace Json
}   // namespace Utils

#endif   // ES_CORE_UTILS_JSON_LOOSE_H
