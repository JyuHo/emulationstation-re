#include "utils/StringUtil.h"

#include "utils/RustText.h"

#include <cstdio>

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
			char hex[10];
			hex[0] = 0;
			auto len = snprintf(hex, sizeof(hex) - 1, "%08X", color);
			hex[len] = 0;
			return hex;
		}
	}   // namespace String
}   // namespace Utils
