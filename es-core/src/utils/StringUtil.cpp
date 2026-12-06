#include "utils/StringUtil.h"
#include "utils/StringUtilInternal.h"

#include <algorithm>
#include <stdarg.h>
#include <cstring>

#include <unistd.h>

#include "han.h"

namespace Utils
{
	namespace String
	{

		std::string toLower(const std::string& _string)
		{
			std::string text = _string;

			size_t i = 0;
			while (i < text.length())
			{
				char c = text[i];
				if ((c & 0x80) == 0)
				{
					if (c >= 'A' && c <= 'Z')
						text[i] = c + 0x20;

					i++;
					continue;
				}

				int pos = i;
				wchar_t character = (wchar_t)chars2Unicode(text, i);
				wchar_t unicode = tolowerUnicode(character);
				if (unicode != character)
				{
					int charSize = i - pos;
					if (charSize == 2)
					{
						text[pos] = (char)(((unicode >> 6) & 0xFF) | 0xC0);
						text[pos + 1] = (char)((unicode & 0x3F) | 0x80);
					}
					else if (charSize == 3)
					{
						text[pos] += (char)(((unicode >> 12) & 0xFF) | 0xE0);
						text[pos + 1] += (char)(((unicode >> 6) & 0x3F) | 0x80);
						text[pos + 2] += (char)((unicode & 0x3F) | 0x80);
					}
				}
			}

			return text;
		}

		std::string toUpper(const std::string& _string)
		{
			std::string text = _string;

			size_t i = 0;
			while (i < text.length())
			{
				char c = text[i];
				if ((c & 0x80) == 0)
				{
					if (c >= 'a' && c <= 'z')
						text[i] = c - 0x20;

					i++;
					continue;
				}

				int pos = i;
				wchar_t character = (wchar_t)chars2Unicode(text, i);
				wchar_t unicode = toupperUnicode(character);
				if (unicode != character)
				{
					int charSize = i - pos;
					if (charSize == 2)
					{
						text[pos] = (char)(((unicode >> 6) & 0xFF) | 0xC0);
						text[pos + 1] = (char)((unicode & 0x3F) | 0x80);
					}
					else if (charSize == 3)
					{
						text[pos] += (char)(((unicode >> 12) & 0xFF) | 0xE0);
						text[pos + 1] += (char)(((unicode >> 6) & 0x3F) | 0x80);
						text[pos + 2] += (char)((unicode & 0x3F) | 0x80);
					}
				}
			}

			return text;
		}

	}   // namespace String
}   // namespace Utils
