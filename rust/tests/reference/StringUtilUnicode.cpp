#include "reference/StringUtil.h"
#include "reference/StringUtilInternal.h"

#include <cstring>

namespace Reference
{
	namespace String
	{
		// NOLINTBEGIN(bugprone-signed-bitwise, bugprone-signed-char-misuse)
		unsigned int chars2Unicode(const std::string& _string, size_t& _cursor)
		{
			unsigned const char checkCharType = _string[_cursor];
			unsigned int result = '?';

			// 0xxxxxxx, one byte character.
			if (checkCharType <= 0x7F)
			{
				// 0xxxxxxx
				result = static_cast<unsigned char>(_string[_cursor++]);
			}
			// 11110xxx, four byte character.
			else if (checkCharType >= 0xF0 && _cursor < _string.length() - 2)
			{
				// 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx
				result = (static_cast<unsigned char>(_string[_cursor++]) & 0x07) << 18;
				result |= (static_cast<unsigned char>(_string[_cursor++]) & 0x3F) << 12;
				result |= (static_cast<unsigned char>(_string[_cursor++]) & 0x3F) << 6;
				result |= static_cast<unsigned char>(_string[_cursor++]) & 0x3F;
			}
			// 1110xxxx, three byte character.
			else if (checkCharType >= 0xE0 && _cursor < _string.length() - 1)
			{
				// 1110xxxx 10xxxxxx 10xxxxxx
				result = (static_cast<unsigned char>(_string[_cursor++]) & 0x0F) << 12;
				result |= (static_cast<unsigned char>(_string[_cursor++]) & 0x3F) << 6;
				result |= static_cast<unsigned char>(_string[_cursor++]) & 0x3F;
			}
			// 110xxxxx, two byte character.
			else if (checkCharType >= 0xC0 && _cursor < _string.length())
			{
				// 110xxxxx 10xxxxxx
				result = (static_cast<unsigned char>(_string[_cursor++]) & 0x1F) << 6;
				result |= static_cast<unsigned char>(_string[_cursor++]) & 0x3F;
			}
			else
			{
				// Error, invalid character.
				++_cursor;
			}

			return result;

		}   // chars2Unicode

		std::string unicode2Chars(const unsigned int _unicode)
		{
			std::string result;

			if (_unicode < 0x80)   // one byte character
			{
				result += static_cast<char>(((_unicode) & 0xFF));
			}
			else if (_unicode < 0x800)   // two byte character
			{
				result += static_cast<char>(((_unicode >> 6) & 0xFF) | 0xC0);
				result += static_cast<char>(((_unicode) & 0x3F) | 0x80);
			}
			else if (_unicode < 0xFFFF)   // three byte character
			{
				result += static_cast<char>(((_unicode >> 12) & 0xFF) | 0xE0);
				result += static_cast<char>(((_unicode >> 6) & 0x3F) | 0x80);
				result += static_cast<char>(((_unicode) & 0x3F) | 0x80);
			}
			else if (_unicode <= 0x1fffff)   // four byte character
			{
				result += static_cast<char>(((_unicode >> 18) & 0xFF) | 0xF0);
				result += static_cast<char>(((_unicode >> 12) & 0x3F) | 0x80);
				result += static_cast<char>(((_unicode >> 6) & 0x3F) | 0x80);
				result += static_cast<char>(((_unicode) & 0x3F) | 0x80);
			}
			else
			{
				// error, invalid unicode
				result += '?';
			}

			return result;

		}   // unicode2Chars
	}   // namespace String
	// NOLINTEND(bugprone-signed-bitwise, bugprone-signed-char-misuse)
}   // namespace Reference
