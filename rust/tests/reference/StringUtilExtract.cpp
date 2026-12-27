#include "reference/StringUtil.h"

#include <algorithm>

namespace Reference
{
	namespace String
	{
		std::string extractString(const std::string& _string, const std::string& startDelimiter, const std::string& endDelimiter, bool keepDelimiter)
		{
			auto ret = extractStrings(_string, startDelimiter, endDelimiter, keepDelimiter);
			if (ret.size() > 0)
				return ret[0];

			return "";
		}

		std::vector<std::string> extractStrings(const std::string& _string, const std::string& startDelimiter, const std::string& endDelimiter, bool keepDelimiter)
		{
			std::vector<std::string> ret;

			if (!startDelimiter.empty() && !endDelimiter.empty())
			{
				size_t pos = 0;
				while (pos != std::string::npos)
				{
					pos = _string.find(startDelimiter, pos);
					if (pos == std::string::npos)
						break;

					auto end = _string.find(endDelimiter, pos + startDelimiter.size());
					if (end == std::string::npos)
						break;

					std::string value = keepDelimiter ? _string.substr(pos, end - pos + endDelimiter.length()) : _string.substr(pos + startDelimiter.size(), end - (pos + startDelimiter.size()));
					if (!value.empty())
						ret.push_back(value);

					pos = end + endDelimiter.size();
				}
			}

			return ret;
		}
	}   // namespace String
}   // namespace Reference
