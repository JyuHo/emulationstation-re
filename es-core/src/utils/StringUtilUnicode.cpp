#include "utils/StringUtil.h"

#include "utils/RustText.h"

// Computed by rust/es-utils/src/unicode.rs.

namespace Utils
{
	namespace String
	{
		unsigned int chars2Unicode(const std::string& _string, size_t& _cursor)
		{
			return es_text_code(RustText::view(_string), &_cursor);
		}

		std::string unicode2Chars(const unsigned int _unicode)
		{
			std::string result;
			es_code_text(_unicode, &result, RustText::append);
			return result;
		}
	}   // namespace String
}   // namespace Utils
