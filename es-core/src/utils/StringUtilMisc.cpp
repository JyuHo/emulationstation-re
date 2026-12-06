#include "utils/StringUtil.h"

#include <algorithm>
#include <cstring>

namespace Utils
{
	namespace String
	{
		std::string padLeft(const std::string& data, const size_t& totalWidth, const char& padding)
		{
			if (data.length() >= totalWidth)
				return data;

			std::string ret = data;
			ret.insert(0, totalWidth - ret.length(), padding);
			return ret;
		}

		int occurs(const std::string& str, char target)
		{
			int count = 0;

			for (char ch : str)
				if (ch == target)
					count++;

			return count;
		}

		bool isPrintableChar(char c)
		{
			return std::isprint(c);
		}
	}   // namespace String
}   // namespace Utils
