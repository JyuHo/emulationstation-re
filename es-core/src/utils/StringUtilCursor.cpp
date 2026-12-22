#include "utils/StringUtil.h"

#include "utils/RustText.h"

// Computed by rust/es-utils/src/unicode.rs.

namespace Utils
{
	namespace String
	{
		size_t nextCursor(const std::string& _string, const size_t _cursor)
		{
			return es_text_move_cursor(RustText::view(_string), _cursor, 1);
		}

		size_t prevCursor(const std::string& _string, const size_t _cursor)
		{
			return es_text_move_cursor(RustText::view(_string), _cursor, -1);
		}

		size_t moveCursor(const std::string& _string, const size_t _cursor, const int _amount)
		{
			return es_text_move_cursor(RustText::view(_string), _cursor, _amount);
		}
	}   // namespace String
}   // namespace Utils
