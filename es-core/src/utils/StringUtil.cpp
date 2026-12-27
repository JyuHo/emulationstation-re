#include "utils/StringUtil.h"

#include "utils/RustText.h"

// Upper and lower case, computed by rust/es-utils/src/case.rs.

namespace Utils
{
	namespace String
	{
		std::string toLower(const std::string& _string)
		{
			std::string text = _string;
			text.resize(es_text_lower(reinterpret_cast<uint8_t*>(text.data()), text.size()));
			return text;
		}

		std::string toUpper(const std::string& _string)
		{
			std::string text = _string;
			text.resize(es_text_upper(reinterpret_cast<uint8_t*>(text.data()), text.size()));
			return text;
		}

	}   // namespace String
}   // namespace Utils
