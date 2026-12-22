#include "reference/StringUtil.h"
#include "reference/StringUtilInternal.h"

#include "reference/han.h"

#include <algorithm>
#include <cstring>

namespace Reference
{
	namespace String
	{
		// NOLINTBEGIN(bugprone-signed-bitwise, bugprone-signed-char-misuse)
		bool startsWithIgnoreCase(const std::string& name1, const std::string& name2)
		{
			auto makeUp = [](unsigned int c)
			{
				if ((c & 0x80u) == 0)
					return toupper(c);
				return (int)toupperUnicode(c);
			};

			size_t p1 = 0;
			size_t p2 = 0;

			while (true)
			{
				int u1 = makeUp(chars2Unicode(name1, p1));
				int u2 = makeUp(chars2Unicode(name2, p2));

				if (u1 != 0 && u2 == 0)
					return true;

				if (u1 != u2)
					return false;
			}
		}

		int compareIgnoreCase(const std::string& name1, const std::string& name2)
		{
			size_t p1 = 0;
			size_t p2 = 0;

			int u1, u2;
			unsigned char c1, c2;

			while (true)
			{
				c1 = name1[p1];
				if ((c1 & 0x80) == 0)
				{
					if (c1 >= 'a' && c1 <= 'z')
						u1 = c1 - 0x20;
					else
						u1 = c1;

					p1++;
				}
				else
					u1 = toupperUnicode(chars2Unicode(name1, p1));

				c2 = name2[p2];
				if ((c2 & 0x80) == 0)
				{
					if (c2 >= 'a' && c2 <= 'z')
						u2 = c2 - 0x20;
					else
						u2 = c2;

					p2++;
				}
				else
					u2 = toupperUnicode(chars2Unicode(name2, p2));

				if (u1 == 0 && u2 != 0)
					return -1;
				else if (u1 != 0 && u2 == 0)
					return 1;
				else if (u1 == 0 || u2 == 0)
					return 0;

				u1 -= u2;
				if (u1)
					return u1;
			}
		}

		bool containsIgnoreCase(const std::string& _string, const std::string& _what)
		{
			auto it = std::search(
			    _string.begin(), _string.end(),
			    _what.begin(), _what.end(),
			    [](char ch1, char ch2)
			    { return toupper(ch1) == toupper(ch2); });

			return (it != _string.end());
		}

		bool containsIgnoreCasePinyin(const std::string& _string, const std::string& _what)
		{
			std::vector<const char*> vpinyin;
			size_t len = _string.size();
			size_t idx = 0;
			bool ret = false;

			vpinyin.reserve(len);
			while (idx < len)
			{
				int code = chars2Unicode(_string, idx);
				if (code < 0x80)
				{
					vpinyin.push_back(hanAsciiChar((unsigned char)_string[idx - 1]));
				}
				else
				{
					ret = true;
					auto it = hanPinyinMap().find(code);
					if (it != hanPinyinMap().end())
					{
						vpinyin.push_back(it->second);
					}
					else
					{
						vpinyin.push_back(nullptr);
					}
				}
			}
			if (!ret)
				return false;   // all chars < 0x80

			auto it = std::search(
			    vpinyin.begin(), vpinyin.end(),
			    _what.begin(), _what.end(),
			    [](const char* ptr, char ch2)
			    {
				    if (!ptr)
					    return false;
				    for (;;)
				    {
					    char ch1 = *ptr++;
					    if (!ch1)
						    return false;
					    if (toupper(ch1) == toupper(ch2))
						    return true;
				    }
			    });
			return (it != vpinyin.end());
		}

		std::string proper(const std::string& _string)
		{
			if (_string.length() <= 1)
				return Reference::String::toUpper(_string);

			return Reference::String::toUpper(_string.substr(0, 1)) + Reference::String::toLower(_string.substr(1));
		}
	}   // namespace String
	// NOLINTEND(bugprone-signed-bitwise, bugprone-signed-char-misuse)
}   // namespace Reference
