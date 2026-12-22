#include "reference/StringUtilInternal.h"

#include <cstdlib>

namespace Reference
{
	namespace String
	{
		// Generated Unicode case-mapping pairs. Kept in a data include so the
		// tables do not inflate the maintainability index of this unit.
#include "reference/StringUtilUnicodeTables.inc"

		static int compareWchar(const void* a, const void* b)
		{
			if (*(wchar_t*)a < *(wchar_t*)b)
				return -1;
			else if (*(wchar_t*)a > *(wchar_t*)b)
				return 1;

			return 0;
		}

		wchar_t tolowerUnicode(const wchar_t& c)
		{
			wchar_t* p = (wchar_t*)bsearch(&c, unicode_uppers, sizeof(unicode_uppers) / sizeof(wchar_t), sizeof(wchar_t), compareWchar);
			if (p)
				return *(unicode_lowers + (p - unicode_uppers));

			return c;
		}

		wchar_t toupperUnicode(const wchar_t& c)
		{
			wchar_t* p = (wchar_t*)bsearch(&c, unicode_lowers, sizeof(unicode_lowers) / sizeof(wchar_t), sizeof(wchar_t), compareWchar);
			if (p)
				return *(unicode_uppers + (p - unicode_lowers));

			return c;
		}
	}   // namespace String
}   // namespace Reference
