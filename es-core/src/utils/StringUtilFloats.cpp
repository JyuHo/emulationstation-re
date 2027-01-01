#include "utils/StringUtil.h"

#include "es_rust_core_helpers.h"
#include "utils/RustText.h"

namespace Utils
{
	namespace String
	{
		float toFloat(const std::string& string)
		{
			return es_text_to_float(RustText::view(string));
		}

		double toDouble(const std::string& string)
		{
			return es_text_to_double(RustText::view(string));
		}

		std::string decodeXmlString(const std::string& string)
		{
			std::string ret = string;

			ret = replace(ret, "&amp;", "&");
			ret = replace(ret, "&apos;", "'");
			ret = replace(ret, "&lt;", "<");
			ret = replace(ret, "&gt;", ">");
			ret = replace(ret, "&quot;", "\"");
			ret = replace(ret, "&nbsp;", " ");
			ret = replace(ret, "&#39;", "'");

			return ret;
		}

		std::string toHexString(unsigned int color)
		{
			std::string hex;
			es_core_hex_string(color, &hex, RustText::append);
			return hex;
		}
	}   // namespace String
}   // namespace Utils
