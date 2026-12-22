#pragma once

#include <cwchar>

namespace Reference
{
	namespace String
	{
		// Unicode case helpers shared by toLower()/toUpper() and the cursor code.
		wchar_t tolowerUnicode(const wchar_t& c);
		wchar_t toupperUnicode(const wchar_t& c);
	}   // namespace String
}   // namespace Reference
