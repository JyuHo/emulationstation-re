#include "utils/StringUtilInternal.h"

#include "es_rust.h"

// Case of one letter, for the comparisons. The tables are in rust/es-utils/src/case_tables.rs.

namespace Utils
{
	namespace String
	{
		wchar_t tolowerUnicode(const wchar_t& c)
		{
			return static_cast<wchar_t>(es_code_lower(static_cast<uint32_t>(c)));
		}

		wchar_t toupperUnicode(const wchar_t& c)
		{
			return static_cast<wchar_t>(es_code_upper(static_cast<uint32_t>(c)));
		}
	}   // namespace String
}   // namespace Utils
