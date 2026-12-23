#pragma once
#ifndef ES_REFERENCE_HTML_COLOR_H
#define ES_REFERENCE_HTML_COLOR_H

#include <string>
#include <cstring>

namespace Reference
{
	namespace HtmlColor
	{
		unsigned int parse(const std::string& str);
		bool isHtmlColor(const std::string& str);
		unsigned int applyColorOpacity(unsigned int color, unsigned char opacity);
	}
}

#endif // ES_REFERENCE_HTML_COLOR_H
