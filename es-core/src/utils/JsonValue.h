#pragma once
#ifndef ES_CORE_UTILS_JSON_VALUE_H
#define ES_CORE_UTILS_JSON_VALUE_H

#include "es_rust_json.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace Utils
{
	namespace Json
	{
		// A value of a document, valid as long as the document is there. A missing value can be asked anything: it has
		// no type, no text and no child, so a whole path can be followed before looking at the result.
		class Value
		{
		  public:
			Value() = default;
			Value(EsJson* json, size_t node);

			bool exists() const;
			bool isNull() const;
			bool isBool() const;
			bool isInteger() const;   // a whole number that an int64_t can hold
			bool isNumber() const;
			bool isText() const;
			bool isArray() const;
			bool isObject() const;

			// What the value is, or the fallback when it has another type
			std::string text(const std::string& fallback = "") const;
			int64_t integer(int64_t fallback = 0) const;
			double number(double fallback = 0) const;
			bool boolean(bool fallback = false) const;

			// The key of a value of an object
			std::string name() const;

			// The value of an object with this key, that can be missing
			Value operator[](std::string_view name) const;

			// What an array or an object contains
			size_t size() const;
			std::vector<Value> children() const;

			// These functions change the document. What is not an object, or an array, becomes one
			Value getOrAdd(std::string_view name) const;
			Value append() const;
			void setText(std::string_view text) const;
			void setInteger(int64_t value) const;
			void setBoolean(bool value) const;
			void setArray() const;
			void setObject() const;

			// For the functions of es_rust.h: null when there is no value
			EsJson* document() const
			{
				return mJson;
			}

			size_t index() const
			{
				return mNode;
			}

		  private:
			EsJsonKind kind() const;

			EsJson* mJson = nullptr;
			size_t mNode = 0;
		};
	}   // namespace Json
}   // namespace Utils

#endif   // ES_CORE_UTILS_JSON_VALUE_H
