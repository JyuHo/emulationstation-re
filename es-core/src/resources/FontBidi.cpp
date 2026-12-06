#include "resources/Font.h"

#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "math/Misc.h"
#include "LocaleES.h"

#include "ResourceManager.h"
#include "TextureResource.h"
#include "Settings.h"
#include "ImageIO.h"
#include <algorithm>
#include "math/Transform4x4f.h"

#ifdef HAVE_FRIBIDI
#include <fribidi.h>
#endif

#ifdef HAVE_HARFBUZZ
#include <hb.h>
#include <hb-ft.h>
#endif

#include "resources/FontInternal.h"

// NOLINTBEGIN(bugprone-signed-bitwise, bugprone-signed-char-misuse)
bool isBidiChar(char c)
{
	return (c & 0xE0) == 0xC0 && (c & 0x10) == 0x10;
}

std::string Font::processRTLText(const std::string& text)
{
#ifdef HAVE_FRIBIDI
	if (text.empty())
		return text;

	std::vector<std::string> lines = Utils::String::split(text, '\n', false);
	std::string result;

	for (size_t i = 0; i < lines.size(); ++i)
	{
		const std::string& line = lines[i];

		if (!line.empty())
		{
			size_t len = line.length();

			// 1. Convert UTF-8 to UTF-32 for FriBidi
			std::vector<FriBidiChar> unicode_in(len + 1);
			std::vector<FriBidiChar> unicode_out(len + 1);
			int ulen = fribidi_charset_to_unicode(FRIBIDI_CHAR_SET_UTF8, line.c_str(), len, unicode_in.data());

			// 2. Apply FriBidi for shaping + reorganisation BiDi
			FriBidiParType base_dir = FRIBIDI_PAR_ON;   // auto dectect, to apply ponctuation depending on the language
			fribidi_boolean ok = fribidi_log2vis(unicode_in.data(), ulen, &base_dir, unicode_out.data(), nullptr, nullptr, nullptr);

			if (ok)
			{
				// 3. Convert UTF-32 to UTF-8 for es
				std::vector<char> utf8_out(len * 4 + 1);
				int out_len = fribidi_unicode_to_charset(FRIBIDI_CHAR_SET_UTF8, unicode_out.data(), ulen, utf8_out.data());
				result += std::string(utf8_out.data(), out_len);
			}
			else
			{
				result += line;
			}
		}

		if (i < lines.size() - 1)
			result += '\n';
	}

	return result;
#else
	return text;
#endif
}

std::string tryFastBidi(const std::string& text)
{
	std::string ret = "";

	size_t lastCursor = 0;
	size_t i = 0;
	while (i < text.length())
	{
		const char& c = text[i];

		if ((c & 0xE0) == 0xC0)
		{
			if (isBidiChar(c))
			{
				ret.insert(lastCursor, text.substr(i + 1, 1));
				ret.insert(lastCursor, text.substr(i, 1));
				i += 2;
			}
			else
			{
				ret += text[i++];
				ret += text[i++];
				lastCursor = i;
			}
		}
		else if ((c & 0xF0) == 0xE0)
		{
			ret += text[i++];
			ret += text[i++];
			ret += text[i++];
			lastCursor = i;
		}
		else if ((c & 0xF8) == 0xF0)
		{
			ret += text[i++];
			ret += text[i++];
			ret += text[i++];
			ret += text[i++];
			lastCursor = i;
		}
		else
		{
			if (c == 32 && i + 1 < text.length() && isBidiChar(text[i + 1]) && i > 1 && isBidiChar(text[i - 2]))
			{
				ret.insert(lastCursor, text.substr(i, 1));
				i++;
			}
			else
			{
				ret += text[i++];
				lastCursor = i;
			}
		}
	}

	return ret;
}
// NOLINTEND(bugprone-signed-bitwise, bugprone-signed-char-misuse)
