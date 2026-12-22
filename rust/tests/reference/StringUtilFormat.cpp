#include "reference/StringUtil.h"

#include <algorithm>
#include <cstdarg>
#include <cstring>

namespace Reference
{
	namespace String
	{
		std::string format(const char* _format, ...)
		{
			va_list args;
			va_list copy;

			va_start(args, _format);

			va_copy(copy, args);
			const int length = vsnprintf(nullptr, 0, _format, copy);
			va_end(copy);

			char* buffer = new char[length + 1];
			va_copy(copy, args);
			vsnprintf(buffer, length + 1, _format, copy);
			va_end(copy);

			va_end(args);

			std::string out(buffer);
			delete[] buffer;

			return out;

		}   // format

		// Simple XOR scrambling of a string, with an accompanying key
		std::string scramble(const std::string& _input, const std::string& key)
		{
			std::string buffer = _input;

			for (size_t i = 0; i < _input.size(); ++i)
			{
				buffer[i] = static_cast<char>(static_cast<unsigned char>(_input[i]) ^ static_cast<unsigned char>(key[i]));
			}

			return buffer;

		}   // scramble

		std::vector<std::string> split(const std::string& s, char seperator, bool removeEmptyEntries)
		{
			std::vector<std::string> output;

			if (s.empty())
				return output;

			const char* src = s.c_str();

			while (true)
			{
				const char* d = strchr(src, seperator);
				size_t len = (d) ? d - src : strlen(src);

				if (len || !removeEmptyEntries)
					output.push_back(std::string(src, len));   // capture token

				if (d)
					src += len + 1;
				else
					break;
			}

			return output;
		}

		std::vector<std::string> splitAny(const std::string& s, const std::string& seperator, bool removeEmptyEntries)
		{
			std::vector<std::string> output;

			unsigned prev_pos = 0;
			auto pos = s.find_first_of(seperator);
			while (pos != std::string::npos)
			{
				std::string token = s.substr(prev_pos, pos - prev_pos);
				if (!removeEmptyEntries || !token.empty())
					output.push_back(token);

				pos++;
				prev_pos = pos;
				pos = s.find_first_of(seperator, pos);
			}

			if (prev_pos < s.length())
			{
				std::string token = s.substr(prev_pos);
				if (!removeEmptyEntries || !token.empty())
					output.push_back(token);   // Last word
			}

			return output;
		}

		std::string join(const std::vector<std::string>& items, const std::string& separator)
		{
			std::string data;

			for (const auto& line : items)
			{
				if (!data.empty())
					data += separator;

				data += line;
			}

			return data;
		}
	}   // namespace String
}   // namespace Reference
