#pragma once
#ifndef ES_CORE_UTILS_RUST_TEXT_H
#define ES_CORE_UTILS_RUST_TEXT_H

// Passes texts between std::string and the functions of es_rust.h.

#include "es_rust_text.h"

#include <string>
#include <string_view>
#include <vector>

namespace Utils
{
	namespace RustText
	{
		inline EsText view(std::string_view text)
		{
			return { reinterpret_cast<const uint8_t*>(text.data()), text.size() };
		}

		inline std::string text(EsText text)
		{
			return std::string(reinterpret_cast<const char*>(text.data), text.length);
		}

		// EsAppend for a std::string: puts the pieces end to end
		inline void append(void* out, const uint8_t* data, size_t length) noexcept
		{
			static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
		}

		// EsAppend for a std::vector<std::string>: each text is an item
		inline void addItem(void* out, const uint8_t* data, size_t length) noexcept
		{
			static_cast<std::vector<std::string>*>(out)->emplace_back(reinterpret_cast<const char*>(data), length);
		}
	}   // namespace RustText
}   // namespace Utils

#endif   // ES_CORE_UTILS_RUST_TEXT_H
