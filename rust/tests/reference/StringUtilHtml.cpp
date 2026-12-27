#include "reference/StringUtil.h"

#include <algorithm>
#include <cstring>

namespace Reference
{
	namespace String
	{
		std::string removeHtmlTags(const std::string& html)
		{
			if (html.empty())
				return html;

			std::string text = html;

			size_t start = 0;
			while ((start = text.find('<', start)) != std::string::npos)
			{
				size_t end = text.find('>', start);
				if (end != std::string::npos && end >= start)
					text = text.erase(start, end - start + 1);
				else
				{
					start++;
					if (start >= text.size())
						break;
				}
			}

			return trim(text);
		}
	}   // namespace String
}   // namespace Reference
