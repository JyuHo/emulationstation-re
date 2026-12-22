#include "utils/StringUtil.h"

#include "utils/RustText.h"

// Computed by rust/es-utils/src/compare.rs.

namespace Utils
{
	namespace String
	{
		bool startsWithIgnoreCase(const std::string& name1, const std::string& name2)
		{
			return es_text_starts_with_ignore_case(RustText::view(name1), RustText::view(name2));
		}

		int compareIgnoreCase(const std::string& name1, const std::string& name2)
		{
			return es_text_compare_ignore_case(RustText::view(name1), RustText::view(name2));
		}

		bool containsIgnoreCase(const std::string& _string, const std::string& _what)
		{
			return es_text_contains_ignore_case(RustText::view(_string), RustText::view(_what));
		}

		bool containsIgnoreCasePinyin(const std::string& _string, const std::string& _what)
		{
			return es_text_contains_pinyin(RustText::view(_string), RustText::view(_what));
		}

		std::string proper(const std::string& _string)
		{
			if (_string.length() <= 1)
				return Utils::String::toUpper(_string);

			return Utils::String::toUpper(_string.substr(0, 1)) + Utils::String::toLower(_string.substr(1));
		}
	}   // namespace String
}   // namespace Utils
