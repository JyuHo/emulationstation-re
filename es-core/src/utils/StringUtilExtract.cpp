#include "utils/StringUtil.h"

#include "utils/RustText.h"

namespace Utils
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
			es_text_extract(RustText::view(_string), RustText::view(startDelimiter), RustText::view(endDelimiter), keepDelimiter, &ret, RustText::addItem);
			return ret;
		}
	}   // namespace String
}   // namespace Utils
