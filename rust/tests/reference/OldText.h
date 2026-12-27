#pragma once
#ifndef ES_RUST_TESTS_REFERENCE_OLD_TEXT_H
#define ES_RUST_TESTS_REFERENCE_OLD_TEXT_H

// How TextComponent and TextListComponent cut and moved their texts before Rust. Only for the tests.

#include "math/Misc.h"
#include "math/Vector2f.h"
#include "utils/StringUtil.h"

#include <string>

namespace OldText
{
	// The font of the tests: every byte has a width
	inline float width(const std::string& text)
	{
		float sum = 0.0f;
		for (unsigned char c : text)
			sum += static_cast<float>(c % 13) * 1.37f;
		return sum;
	}

	struct State
	{
		int offset = 0;
		int offset2 = 0;
		int time = 0;
	};

	inline bool isMultiline(int multiline, bool horizontal, float height, int sy, float lineHeight)
	{
		bool isMultiline = multiline == 1;
		if (multiline == 0)
			isMultiline = !horizontal && (height == 0 || sy > lineHeight * 1.8f);
		return isMultiline;
	}

	inline std::string oneLine(std::string text, int sx, bool noScroll, bool& isLong)
	{
		size_t newline = text.find('\n');
		if (newline != std::string::npos)
			text = text.substr(0, newline);
		const bool addAbbrev = newline != std::string::npos;

		float size = width(text);
		isLong = sx && text.size() && size > (sx + 1);
		if (sx && text.size() && (size > (sx + 1) || addAbbrev) && noScroll)
		{
			const std::string abbrev = "...";
			const float abbrevSize = width(abbrev);
			std::string textCopy = text;
			size_t cursor = 0;
			while (cursor < textCopy.size())
			{
				auto newCursor = Utils::String::nextCursor(textCopy, cursor);
				if (cursor == newCursor)
					continue;
				cursor = newCursor;

				std::string testText = textCopy.substr(0, cursor);
				size = width(testText);
				if (size + abbrevSize > sx)
					break;
				text = testText;
			}
			text.append(abbrev);
		}
		return text;
	}

	inline int wholeLines(int height, float lineHeight)
	{
		if (lineHeight > 0)
		{
			auto lines = (int)(height / lineHeight);
			height = lineHeight * lines + 1;
		}
		return height;
	}

	inline void goAround(State& s, int deltaTime, float textLength, float limit, float alphabetWidth, float delay, bool isList)
	{
		s.offset = 0;
		s.offset2 = 0;
		if (textLength > limit)
		{
			const float speed = alphabetWidth * 0.247f;
			const float scrollLength = textLength;
			const float returnLength = speed * 1.5f;
			const float scrollTime = (scrollLength * 1000) / speed;
			const float returnTime = (returnLength * 1000) / speed;
			const int maxTime = (int)(delay + scrollTime + returnTime);

			s.time += deltaTime;
			while (s.time > maxTime)
				s.time -= maxTime;

			s.offset = (int)(Math::Scroll::loop(delay, scrollTime + returnTime, (float)s.time, scrollLength + returnLength));
			if (s.offset > (scrollLength - (limit - returnLength)))
			{
				s.offset2 = (int)(s.offset - (scrollLength + returnLength));
				if (s.offset2 == 0 && !isList)
					s.offset = 0;
			}
		}
	}

	inline void goDown(State& s, int deltaTime, int textLength, int limit, int scrollDelay, int scrollSpeed)
	{
		if (textLength > limit)
		{
			s.time += deltaTime;
			while (s.time >= scrollSpeed)
			{
				s.offset += 1;
				s.time -= scrollSpeed;
			}

			if (textLength < limit)
				s.offset = 0;
			else if (s.offset + limit >= textLength)
			{
				s.offset = textLength - limit;
				s.offset2 += deltaTime;
				if (s.offset2 >= 6000)
				{
					s.offset = 0;
					s.offset2 = 0;
					s.time = -scrollDelay + scrollSpeed;
				}
			}
		}
	}

	inline unsigned int fade(unsigned int color, unsigned char opacity)
	{
		return (color & 0xFFFFFF00u) | (unsigned char)((color & 0xFFu) * (opacity / 255.0));
	}

	inline void reflection(unsigned int color, unsigned char opacity, const Vector2f& parts, unsigned int out[2])
	{
		float baseOpacity = opacity / 255.0;
		float alpha = baseOpacity * ((color & 0x000000ffu)) / 255.0;
		float alpha2 = baseOpacity * alpha * parts.y();
		alpha *= parts.x();
		out[0] = (color & 0xffffff00) + (unsigned char)(255.0 * alpha);
		out[1] = (color & 0xffffff00) + (unsigned char)(255.0 * alpha2);
	}
}   // namespace OldText

#endif   // ES_RUST_TESTS_REFERENCE_OLD_TEXT_H
