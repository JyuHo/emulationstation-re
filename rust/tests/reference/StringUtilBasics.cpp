#include "reference/StringUtil.h"

#include <algorithm>
#include <cstring>
#include <string_view>

namespace Reference
{
	namespace String
	{
		std::string trim(const std::string& _string)
		{
			const size_t strBegin = _string.find_first_not_of(" \t\r\n");
			if (strBegin == std::string::npos)
				return "";

			const size_t strEnd = _string.find_last_not_of(" \t\r\n");

			const size_t len = strEnd - strBegin + 1;
			if (strBegin == 0 && len == _string.length())
				return _string;

			return _string.substr(strBegin, strEnd - strBegin + 1);

		}   // trim

		std::string replace(const std::string& _string, const std::string& _replace, const std::string& _with)
		{
			if (_replace.empty())
				return _string;

			std::string string = _string;

			size_t pos = 0;
			while ((pos = string.find(_replace, pos)) != std::string::npos)
			{
				string = string.replace(pos, _replace.length(), _with.c_str());
				pos += _with.length();
			}

			return string;

		}   // replace

		std::string shellQuote(const std::string& _string)
		{
			return "'" + replace(_string, "'", "'\\''") + "'";

		}   // shellQuote

		std::string shellEscape(const std::string& _string)
		{
			static const std::string_view special = "\\ \t'\"!$^&*(){}[]?;<>`|#~";

			std::string escaped;
			escaped.reserve(_string.size() + 8);
			for (char c : _string)
			{
				if (c == '\n')
				{
					escaped += "'\n'";   // a backslash before a newline would join the lines
					continue;
				}
				if (special.find(c) != std::string_view::npos)
					escaped += '\\';
				escaped += c;
			}

			return escaped;
		}   // shellEscape

		bool startsWith(const std::string& _string, const std::string& _start)
		{
			return (strncmp(_string.c_str(), _start.c_str(), _start.size()) == 0);
		}   // startsWith

		bool endsWith(const std::string& _string, const std::string& _end)
		{
			if (_end.size() > _string.size())
				return false;
			return (_string.rfind(_end) == (_string.size() - _end.size()));
		}   // endsWith

		std::string removeParenthesis(const std::string& _string)
		{
			static const char remove[4] = { '(', ')', '[', ']' };
			std::string string = _string;
			size_t start;
			size_t end;
			bool done = false;

			while (!done)
			{
				done = true;

				for (size_t i = 0; i < sizeof(remove); i += 2)
				{
					end = string.find_first_of(remove[i + 1]);
					start = string.find_last_of(remove[i + 0], end);

					if ((start != std::string::npos) && (end != std::string::npos))
					{
						string.erase(start, end - start + 1);
						done = false;
					}
				}
			}

			return trim(string);

		}   // removeParenthesis

		std::string vectorToCommaString(stringVector _vector)
		{
			std::string string;

			std::sort(_vector.begin(), _vector.end());

			for (stringVector::const_iterator it = _vector.cbegin(); it != _vector.cend(); ++it)
				string += (string.length() ? "," : "") + (*it);

			return string;

		}   // vectorToCommaString

		stringVector commaStringToVector(const std::string& _string)
		{
			return Reference::String::split(_string, ',', false);
		}
	}   // namespace String
}   // namespace Reference
