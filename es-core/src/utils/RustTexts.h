#pragma once
#ifndef ES_CORE_UTILS_RUST_TEXTS_H
#define ES_CORE_UTILS_RUST_TEXTS_H

#include "utils/RustText.h"

#include <string>
#include <vector>

// The lists of texts that go to the Rust code and come from it

namespace Utils
{
	namespace RustText
	{
		inline std::vector<std::string> texts(const EsTexts& list)
		{
			std::vector<std::string> result;
			for (size_t i = 0; i < list.count; ++i)
				result.push_back(text(list.items[i]));
			return result;
		}

		// The list points to the texts, that must live longer
		template <typename Texts>
		std::vector<EsText> views(const Texts& texts)
		{
			std::vector<EsText> result;
			for (const std::string& item : texts)
				result.push_back(view(item));
			return result;
		}
	}   // namespace RustText
}   // namespace Utils

#endif   // ES_CORE_UTILS_RUST_TEXTS_H
