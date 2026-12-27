#include "utils/StringUtil.h"

#include "utils/RustText.h"

// Computed by rust/es-utils/src/numbers.rs.

namespace Utils
{
	namespace String
	{
		unsigned int fromHexString(const std::string& string)
		{
			return es_text_from_hex(RustText::view(string));
		}

		int toInteger(const std::string& string)
		{
			return es_text_to_integer(RustText::view(string));
		}

		bool toBoolean(const std::string& string)
		{
			// only look at first char
			char first = string[0];

			// 1*, t* (true), T* (True), y* (yes), Y* (YES)
			return (first == '1' || first == 't' || first == 'T' || first == 'y' || first == 'Y');
		}
	}   // namespace String
}   // namespace Utils
