#include "utils/StringUtil.h"
#include "utils/StringUtilKoreanData.h"

#include "han.h"

#include <cstring>

namespace Utils
{
	namespace String
	{
		bool isKorean(const unsigned int uni)
		{
			return (uni >= 0x3131 && uni <= 0x3163) ||   // Unicode range for Hangul consonants and vowels (ㄱ to ㅣ)
			    (uni >= 0xAC00 && uni <= 0xD7A3);        // Unicode range for Hangul syllables (가 to 힣)
		}

		bool isKorean(const char* _string, bool checkFirstChar)
		{
			if (!_string)
				return false;

			size_t len = strlen(_string);
			if (len < 3)
				return false;

			const char* target = _string;
			if (!checkFirstChar)
			{
				const char* ptr = _string + len - 1;
				while (ptr > _string && (static_cast<unsigned char>(*ptr) & 0xC0u) == 0x80u)
					ptr--;

				target = ptr;
			}

			size_t cursor = 0;
			unsigned int uni = chars2Unicode(std::string(target, 3), cursor);

			return isKorean(uni);
		}   // isKorean

		KoreanCharType getKoreanCharType(const char* _string)
		{
			if (!_string || strlen(_string) != 3)
				return KoreanCharType::NONE;

			size_t cursor = 0;
			unsigned int uni = chars2Unicode(std::string(_string), cursor);

			if (uni >= 0x3131 && uni <= 0x314E)
				return KoreanCharType::JAEUM;

			if (uni >= 0x314F && uni <= 0x3163)
				return KoreanCharType::MOEUM;

			return KoreanCharType::NONE;

		}   // getKoreanCharType

		bool splitHangulSyllable(const char* input, const char** chosung, const char** joongsung, const char** jongsung)
		{
			if (!input)
				return false;

			size_t len = strlen(input);
			if (len < 3)
				return false;

			switch (getKoreanCharType(input))
			{
			case KoreanCharType::JAEUM:
				*chosung = input;
				break;
			case KoreanCharType::MOEUM:
				if (joongsung)
					*joongsung = input;
				break;
			default:
				size_t cursor = 0;
				unsigned int unicode = chars2Unicode(input, cursor) - 0xAC00;

				int chosungIdx = unicode / (28 * 21);
				int joongsungIdx = (unicode / 28) % 21;
				int jongsungIdx = unicode % 28;

				*chosung = KOREAN_CHOSUNG_LIST.at(chosungIdx);
				if (joongsung)
					*joongsung = KOREAN_JOONGSUNG_LIST.at(joongsungIdx);
				if (jongsung)
					*jongsung = KOREAN_JONGSUNG_LIST.at(jongsungIdx);
				break;
			}

			return true;
		}
	}   // namespace String
}   // namespace Utils
