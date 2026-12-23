#pragma once
#ifndef ES_CORE_UTILS_JSON_DOCUMENT_H
#define ES_CORE_UTILS_JSON_DOCUMENT_H

// JSON documents that can be changed. They are in Rust: rust/es-utils/src/json.rs.

#include "utils/JsonValue.h"

#include <memory>
#include <string>
#include <string_view>

namespace Utils
{
	namespace Json
	{
		class Document
		{
		  public:
			// If it fails, the document is an empty object
			bool parse(std::string_view text, std::string& error);
			bool parse(std::string_view text);

			// What contains all the other values: an empty object in a new document
			Value root() const;

			// On several lines, with this number of spaces for each level, or on one line when it is negative
			std::string toString(int indentation = -1) const;

		  private:
			std::unique_ptr<EsJson, void (*)(EsJson*)> mDocument{ es_json_new(), es_json_close };
		};
	}   // namespace Json
}   // namespace Utils

#endif   // ES_CORE_UTILS_JSON_DOCUMENT_H
