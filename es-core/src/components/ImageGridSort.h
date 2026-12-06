#pragma once

// Natural sorting helpers for the image grid.
//
// Numbers embedded in labels are compared by value ("Game 2" before "Game 10")
// and text falls back to a case-insensitive ASCII comparison. Keys are built
// once per entry to keep the sort cheap on large grids. The comparison is
// intentionally locale-independent: grid order must be identical regardless of
// the user language, while the displayed labels remain localized elsewhere.
// Numeric keys also accept a leading sign or decimal point.

#include <cctype>
#include <cstdlib>
#include <string>

struct ImageGridSortKey
{
	std::string text;
	double number = 0;
	bool isNumber = false;
};

inline ImageGridSortKey makeImageGridSortKey(const std::string& text)
{
	ImageGridSortKey key;
	key.text = text;

	if (!text.empty() && (std::isdigit((unsigned char)text[0]) || text[0] == '-' || text[0] == '+' || text[0] == '.'))
	{
		char* end = nullptr;
		double value = std::strtod(text.c_str(), &end);
		if (end != text.c_str() && *end == '\0')
		{
			key.number = value;
			key.isNumber = true;
		}
	}

	return key;
}

// "Natural" order: "Game 2" < "Game 10", case-insensitive (ASCII)
inline int compareImageGridNatural(const std::string& a, const std::string& b)
{
	size_t i = 0, j = 0;
	while (i < a.size() && j < b.size())
	{
		if (std::isdigit((unsigned char)a[i]) && std::isdigit((unsigned char)b[j]))
		{
			size_t si = i, sj = j;
			while (si < a.size() && a[si] == '0')
				si++;
			while (sj < b.size() && b[sj] == '0')
				sj++;

			size_t ei = si, ej = sj;
			while (ei < a.size() && std::isdigit((unsigned char)a[ei]))
				ei++;
			while (ej < b.size() && std::isdigit((unsigned char)b[ej]))
				ej++;

			const size_t li = ei - si, lj = ej - sj;
			if (li != lj)
				return li < lj ? -1 : 1;

			int c = a.compare(si, li, b, sj, lj);
			if (c != 0)
				return c < 0 ? -1 : 1;

			i = ei;
			j = ej;
		}
		else
		{
			int ca = std::toupper((unsigned char)a[i]);
			int cb = std::toupper((unsigned char)b[j]);
			if (ca != cb)
				return ca < cb ? -1 : 1;

			i++;
			j++;
		}
	}

	if (i < a.size())
		return 1;
	if (j < b.size())
		return -1;
	return 0;
}

inline int compareImageGridSortKeys(const ImageGridSortKey& a, const ImageGridSortKey& b)
{
	if (a.isNumber && b.isNumber)
		return a.number < b.number ? -1 : (a.number > b.number ? 1 : 0);

	return compareImageGridNatural(a.text, b.text);
}
