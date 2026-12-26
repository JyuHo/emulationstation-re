#include "updates/VersionSuffix.h"

// Order of the pre-releases of a same version. "sort -V" of es-re-update gives the same one.

#include <algorithm>
#include <cctype>

namespace selfupdate
{
	namespace
	{
		bool isDigit(char c)
		{
			return std::isdigit((unsigned char)c) != 0;
		}

		// Takes the number at the start of the text, without its zeros on the left
		std::string takeNumber(std::string& text)
		{
			const auto end = std::find_if_not(text.begin(), text.end(), isDigit);
			std::string number(std::find_if(text.begin(), end, [](char c)
			                       { return c != '0'; }),
			    end);
			text.erase(text.begin(), end);
			return number;
		}
	}   // namespace

	int compareSuffixes(std::string a, std::string b)
	{
		while (!a.empty() && !b.empty())
		{
			if (isDigit(a[0]) && isDigit(b[0]))
			{
				const std::string na = takeNumber(a);
				const std::string nb = takeNumber(b);
				if (na.size() != nb.size())
					return na.size() < nb.size() ? -1 : 1;
				if (na != nb)
					return na < nb ? -1 : 1;
				continue;
			}
			if (a[0] != b[0])
				return a[0] < b[0] ? -1 : 1;
			a.erase(0, 1);
			b.erase(0, 1);
		}
		return (int)!a.empty() - (int)!b.empty();
	}
}   // namespace selfupdate
