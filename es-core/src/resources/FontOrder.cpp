#include "resources/FontLibrary.h"
#include "utils/RustText.h"

#ifdef HAVE_FRIBIDI
#include <fribidi.h>

#include <vector>

namespace
{
	std::string orderLine(const std::string& line)
	{
		if (line.empty())
			return line;

		const auto length = static_cast<FriBidiStrIndex>(line.length());
		std::vector<FriBidiChar> letters(line.length() + 1);
		std::vector<FriBidiChar> ordered(line.length() + 1);
		const FriBidiStrIndex count = fribidi_charset_to_unicode(FRIBIDI_CHAR_SET_UTF8, line.data(), length, letters.data());

		// The first letters tell the direction of the line, and where its punctuation goes
		FriBidiParType direction = FRIBIDI_PAR_ON;
		if (fribidi_log2vis(letters.data(), count, &direction, ordered.data(), nullptr, nullptr, nullptr) == 0)
			return line;

		std::string out(line.length() * 4 + 1, '\0');
		out.resize(fribidi_unicode_to_charset(FRIBIDI_CHAR_SET_UTF8, ordered.data(), count, out.data()));
		return out;
	}
}   // namespace

std::string FontLibrary::orderFromRight(const std::string& text)
{
	std::string out;
	size_t start = 0;
	for (size_t end = text.find('\n'); end != std::string::npos; end = text.find('\n', start))
	{
		out += orderLine(text.substr(start, end - start)) + '\n';
		start = end + 1;
	}
	return out + orderLine(text.substr(start));
}
#else
std::string FontLibrary::orderFromRight(const std::string& text)
{
	std::string out;
	es_text_from_right(Utils::RustText::view(text), &out, Utils::RustText::append);
	return out;
}
#endif
