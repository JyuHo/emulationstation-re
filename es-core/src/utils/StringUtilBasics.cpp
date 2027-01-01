#include "utils/StringUtil.h"

#include "es_rust_core_helpers.h"
#include "utils/RustText.h"

// Computed by rust/es-utils/src/text.rs and rust/es-utils/src/core_helpers.rs.

namespace Utils
{
	namespace String
	{
		std::string trim(const std::string& _string)
		{
			const EsText trimmed = es_text_trim(RustText::view(_string));
			return std::string(reinterpret_cast<const char*>(trimmed.data), trimmed.length);
		}

		std::string replace(const std::string& _string, const std::string& _replace, const std::string& _with)
		{
			std::string string;
			string.reserve(_string.size());
			es_text_replace(RustText::view(_string), RustText::view(_replace), RustText::view(_with), &string, RustText::append);
			return string;
		}

		std::string shellQuote(const std::string& _string)
		{
			std::string quoted;
			es_text_shell_quote(RustText::view(_string), &quoted, RustText::append);
			return quoted;
		}

		std::string shellEscape(const std::string& _string)
		{
			std::string escaped;
			escaped.reserve(_string.size() + 8);
			es_text_shell_escape(RustText::view(_string), &escaped, RustText::append);
			return escaped;
		}

		bool startsWith(const std::string& _string, const std::string& _start)
		{
			return es_text_starts_with(RustText::view(_string), RustText::view(_start));
		}

		bool endsWith(const std::string& _string, const std::string& _end)
		{
			return es_text_ends_with(RustText::view(_string), RustText::view(_end));
		}

		std::string removeParenthesis(const std::string& _string)
		{
			std::string string;
			es_text_remove_parenthesis(RustText::view(_string), &string, RustText::append);
			return string;
		}

		std::string vectorToCommaString(stringVector _vector)
		{
			std::vector<EsText> items;
			items.reserve(_vector.size());
			for (const auto& item : _vector)
				items.push_back(RustText::view(item));
			std::string string;
			es_core_vector_to_comma_string({ items.data(), items.size() }, &string, RustText::append);
			return string;
		}   // vectorToCommaString

		stringVector commaStringToVector(const std::string& _string)
		{
			stringVector output;
			es_core_comma_string_to_vector(RustText::view(_string), &output, RustText::addItem);
			return output;
		}
	}   // namespace String
}   // namespace Utils
