#include "reference/StringUtil.h"

#include <cstring>
#include <sstream>

namespace Reference
{
	namespace String
	{
		float toFloat(const std::string& string)
		{
			if (string.empty())
				return 0.0f;

			const char* str = string.c_str();
			while (*str == ' ')
				str++;

			bool neg = false;
			if (*str == '-')
			{
				neg = true;
				++str;
			}
			else if (*str == '+')
				++str;

			int64_t value = 0;
			for (; *str && *str != '.' && *str != ' '; str++)
			{
				if (*str < '0' || *str > '9')
					return 0;

				value *= 10;
				value += *str - '0';
			}

			if (*str == '.')
			{
				str++;

				int64_t decimal = 0, weight = 1;

				for (; *str && *str != ' '; str++)
				{
					if (*str < '0' || *str > '9')
						return 0;

					decimal *= 10;
					decimal += *str - '0';
					weight *= 10;
				}

				float ret = value + (decimal / (float)weight);
				return neg ? -ret : ret;
			}

			return neg ? -value : value;
		}

		double toDouble(const std::string& string)
		{
			if (string.empty())
				return 0.0f;

			const char* str = string.c_str();
			while (*str == ' ')
				str++;

			bool neg = false;
			if (*str == '-')
			{
				neg = true;
				++str;
			}
			else if (*str == '+')
				++str;

			int64_t value = 0;
			for (; *str && *str != '.' && *str != ' '; str++)
			{
				if (*str < '0' || *str > '9')
					return 0;

				value *= 10;
				value += *str - '0';
			}

			if (*str == '.')
			{
				str++;

				int64_t decimal = 0, weight = 1;

				for (; *str && *str != ' '; str++)
				{
					if (*str < '0' || *str > '9')
						return 0;

					decimal *= 10;
					decimal += *str - '0';
					weight *= 10;
				}

				double ret = value + (decimal / (double)weight);
				return neg ? -ret : ret;
			}

			return neg ? -value : value;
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
}   // namespace Reference
