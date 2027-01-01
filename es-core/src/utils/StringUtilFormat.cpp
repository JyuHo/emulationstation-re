#include "utils/StringUtil.h"

#include "es_rust_core_helpers.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdarg>
#include <cstring>

namespace Utils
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
			es_text_split(RustText::view(s), static_cast<uint8_t>(seperator), removeEmptyEntries, &output, RustText::addItem);
			return output;
		}

		std::vector<std::string> splitAny(const std::string& s, const std::string& seperator, bool removeEmptyEntries)
		{
			std::vector<std::string> output;
			es_text_split_any(RustText::view(s), RustText::view(seperator), removeEmptyEntries, &output, RustText::addItem);
			return output;
		}

		std::string join(const std::vector<std::string>& items, const std::string& separator)
		{
			std::vector<EsText> views;
			views.reserve(items.size());
			for (const auto& item : items)
				views.push_back(RustText::view(item));
			std::string data;
			es_core_join_texts({ views.data(), views.size() }, RustText::view(separator), &data, RustText::append);
			return data;
		}
	}   // namespace String
}   // namespace Utils
