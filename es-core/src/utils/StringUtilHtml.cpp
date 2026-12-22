#include "utils/StringUtil.h"

#include "utils/RustText.h"

namespace Utils
{
	namespace String
	{
		std::string removeHtmlTags(const std::string& html)
		{
			std::string text;
			es_text_remove_html_tags(RustText::view(html), &text, RustText::append);
			return text;
		}
	}   // namespace String
}   // namespace Utils
