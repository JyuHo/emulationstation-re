#include "utils/StringUtil.h"

#include "utils/RustText.h"

// Computed by rust/es-utils/src/korean.rs.

namespace Utils
{
	namespace String
	{
		namespace
		{
			unsigned int firstCode(const std::string& text)
			{
				size_t cursor = 0;
				return chars2Unicode(text, cursor);
			}
		}   // namespace

		bool isKorean(const unsigned int uni)
		{
			const EsKoreanLetters letters = es_korean_letters(uni);
			return letters.initial != nullptr || letters.vowel != nullptr;
		}

		bool isKorean(const char* _string, bool checkFirstChar)
		{
			return _string != nullptr && es_text_is_korean(RustText::view(_string), checkFirstChar);
		}

		KoreanCharType getKoreanCharType(const char* _string)
		{
			if (!_string || strlen(_string) != 3)
				return KoreanCharType::NONE;

			const EsKoreanLetters letters = es_korean_letters(firstCode(_string));
			if ((letters.initial == nullptr) == (letters.vowel == nullptr))   // not Korean, or a whole syllable
				return KoreanCharType::NONE;

			return letters.initial != nullptr ? KoreanCharType::JAEUM : KoreanCharType::MOEUM;
		}

		bool splitHangulSyllable(const char* input, const char** chosung, const char** joongsung, const char** jongsung)
		{
			if (!input)
				return false;

			const EsKoreanLetters letters = es_korean_letters(firstCode(input));
			if (letters.initial != nullptr)
				*chosung = letters.initial;
			if (letters.vowel != nullptr && joongsung)
				*joongsung = letters.vowel;
			if (letters.initial != nullptr && letters.vowel != nullptr && jongsung)
				*jongsung = letters.last != nullptr ? letters.last : " ";

			return letters.initial != nullptr || letters.vowel != nullptr;
		}

		void koreanTextInput(const char* text, std::string& componentText, unsigned int& componentCursor)
		{
			if (!text || strlen(text) != 3 || componentCursor < 3 || componentCursor > componentText.size())
				return;

			const size_t start = componentCursor - 3;   // a Korean character is three bytes long
			std::string typed;
			if (es_korean_type(firstCode(componentText.substr(start, 3)), firstCode(text), &typed, RustText::append))
			{
				componentText.replace(start, 3, typed);
				componentCursor = static_cast<unsigned int>(start + typed.size());
			}
			else
				componentCursor = static_cast<unsigned int>(nextCursor(componentText, componentCursor));
		}
	}   // namespace String
}   // namespace Utils
