#include "reference/StringUtil.h"

namespace Reference
{
	namespace String
	{
		size_t nextCursor(const std::string& _string, const size_t _cursor)
		{
			size_t result = _cursor;

			while (result < _string.length())
			{
				++result;

				if ((static_cast<unsigned char>(_string[result]) & 0xC0u) != 0x80u)   // break if current character is not 10xxxxxx
					break;
			}

			return result;

		}   // nextCursor

		size_t prevCursor(const std::string& _string, const size_t _cursor)
		{
			size_t result = _cursor;

			while (result > 0)
			{
				--result;

				if ((static_cast<unsigned char>(_string[result]) & 0xC0u) != 0x80u)   // break if current character is not 10xxxxxx
					break;
			}

			return result;

		}   // prevCursor

		size_t moveCursor(const std::string& _string, const size_t _cursor, const int _amount)
		{
			size_t result = _cursor;

			if (_amount > 0)
			{
				for (int i = 0; i < _amount; ++i)
					result = nextCursor(_string, result);
			}
			else if (_amount < 0)
			{
				for (int i = _amount; i < 0; ++i)
					result = prevCursor(_string, result);
			}

			return result;

		}   // moveCursor
	}   // namespace String
}   // namespace Reference
