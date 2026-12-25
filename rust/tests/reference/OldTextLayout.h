#pragma once
// The C++ code that es-utils/src/text_layout.rs replaced, on a font given by the test.

#include "utils/StringUtil.h"

#include <map>
#include <string>
#include <utility>

namespace OldTextLayout
{
	using Size = std::pair<float, float>;

	struct Font
	{
		std::map<unsigned int, float> advances;
		std::map<unsigned int, std::string> substituableChars;
		float height = 0.0f;
		bool fixed = false;   // without the empty line before a word that is longer than the lines, at the start of a paragraph

		Size sizeText(const std::string& text, float lineSpacing, float letterSpacing) const;
		std::string wrapText(std::string text, float maxWidth, float letterSpacing) const;
		Size getWrappedTextCursorOffset(const std::string& text, float xLen, size_t stop, float lineSpacing, float letterSpacing) const;
		bool needsShaping(const std::string& text) const;
		float getHeight(float lineSpacing) const { return height * lineSpacing; }
	};

	inline bool isWhiteSpace(unsigned int c)
	{
		return c == ' ' || c == '\n' || c == '\t' || c == '\v' || c == '\f' || c == '\r';
	}

	inline Size Font::sizeText(const std::string& text, float lineSpacing, float letterSpacing) const
	{
		float lineWidth = 0.0f;
		float highestWidth = 0.0f;

		const float lineHeight = getHeight(lineSpacing);

		float y = lineHeight;

		size_t i = 0;
		while (i < text.length())
		{
			unsigned int character = Utils::String::chars2Unicode(text, i);   // advances i

			if (substituableChars.find(character) != substituableChars.cend())
			{
				lineWidth += lineHeight + letterSpacing;
				continue;
			}

			if (character == '\n')
			{
				if (lineWidth > highestWidth)   // widest line
					highestWidth = lineWidth;

				lineWidth = 0.0f;
				y += lineHeight;
			}

			auto glyph = advances.find(character);
			if (glyph != advances.cend())
			{
				lineWidth += glyph->second;
				if (character != '\n')
					lineWidth += letterSpacing;
			}
		}

		if (lineWidth > highestWidth)
			highestWidth = lineWidth;

		return Size(highestWidth, y);
	}

	inline std::string Font::wrapText(std::string text, float maxWidth, float letterSpacing) const
	{
		std::string out;

		int lastCursor = 0;

		while (text.length() > 0)
		{
			size_t cursor = 0;
			float lineWidth = 0.0f;
			size_t lastWhiteSpace = 0;
			while (lineWidth < maxWidth && cursor < text.length())
			{
				lastCursor = cursor;
				unsigned int c = Utils::String::chars2Unicode(text, cursor);

				if (c == (unsigned int)'\n' || c == (unsigned int)'\r')
					lineWidth = 0.0f;
				else
				{
					auto glyph = advances.find(c);
					if (glyph != advances.cend())
						lineWidth += glyph->second + letterSpacing;
				}

				if (isWhiteSpace(c))
					lastWhiteSpace = fixed && c == '\n' ? 0 : cursor;
			}

			if (cursor == text.length())
			{
				out += text;
				text.erase();
			}
			else
			{
				size_t cut = (lastWhiteSpace != 0) ? lastWhiteSpace : lastCursor;
				if (cut == 0)
					break;

				out += text.substr(0, cut) + "\n";
				text.erase(0, cut);
				lineWidth = 0.0f;
			}
		}

		return out;
	}

	inline Size Font::getWrappedTextCursorOffset(const std::string& text, float xLen, size_t stop, float lineSpacing, float letterSpacing) const
	{
		std::string wrappedText = wrapText(text, xLen, letterSpacing);

		float lineWidth = 0.0f;
		float y = 0.0f;

		size_t wrapCursor = 0;
		size_t cursor = 0;
		while (cursor < stop)
		{
			unsigned int wrappedCharacter = Utils::String::chars2Unicode(wrappedText, wrapCursor);
			unsigned int character = Utils::String::chars2Unicode(text, cursor);

			if (wrappedCharacter == '\n' && character != '\n')
			{
				lineWidth = 0.0f;
				y += getHeight(lineSpacing);

				cursor = Utils::String::prevCursor(text, cursor);
				continue;
			}

			if (character == '\n')
			{
				lineWidth = 0.0f;
				y += getHeight(lineSpacing);
				continue;
			}

			auto glyph = advances.find(character);
			if (glyph != advances.cend())
				lineWidth += glyph->second + letterSpacing;
		}

		return Size(lineWidth, y);
	}

	inline bool Font::needsShaping(const std::string& text) const
	{
		bool hasArabic = false;
		size_t cursor = 0;

		while (cursor < text.length())
		{
			unsigned int cp = Utils::String::chars2Unicode(text, cursor);

			if ((cp >= 0x0600 && cp <= 0x06FF) ||
			    (cp >= 0x0750 && cp <= 0x077F) ||
			    (cp >= 0x08A0 && cp <= 0x08FF) ||
			    (cp >= 0xFB50 && cp <= 0xFDFF) ||
			    (cp >= 0xFE70 && cp <= 0xFEFF))
			{
				hasArabic = true;
				continue;
			}

			if ((cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9'))
				return false;

			if (substituableChars.find(cp) != substituableChars.cend())
				return false;
		}

		return hasArabic;
	}
}   // namespace OldTextLayout
