#pragma once
#ifndef ES_REFERENCE_STRING_UTIL_H
#define ES_REFERENCE_STRING_UTIL_H

#include <string>
#include <cstring>
#include <vector>

namespace Reference
{
	namespace String
	{
		typedef std::vector<std::string> stringVector;

		unsigned int chars2Unicode(const std::string& _string, size_t& _cursor);
		std::string unicode2Chars(const unsigned int _unicode);
		size_t nextCursor(const std::string& _string, const size_t _cursor);
		size_t prevCursor(const std::string& _string, const size_t _cursor);
		size_t moveCursor(const std::string& _string, const size_t _cursor, const int _amount);
		std::string toLower(const std::string& _string);
		std::string toUpper(const std::string& _string);
		std::string trim(const std::string& _string);
		std::string replace(const std::string& _string, const std::string& _replace, const std::string& _with);
		// _string as one word for `sh -c`: in single quotes, with any ' inside written '\''
		std::string shellQuote(const std::string& _string);
		// _string as one word for `sh -c`, with a backslash before each character the shell would
		// interpret (a newline is quoted instead): a plain path stays readable
		std::string shellEscape(const std::string& _string);
		bool startsWith(const std::string& _string, const std::string& _start);
		bool endsWith(const std::string& _string, const std::string& _end);
		std::string removeParenthesis(const std::string& _string);
		std::string vectorToCommaString(stringVector _vector);
		stringVector commaStringToVector(const std::string& _string);
		std::string format(const char* _string, ...);
		std::string scramble(const std::string& _input, const std::string& key);

		std::vector<std::string> split(const std::string& s, char seperator, bool removeEmptyEntries = false);
		std::vector<std::string> splitAny(const std::string& s, const std::string& seperator, bool removeEmptyEntries = false);
		std::vector<std::string> extractStrings(const std::string& _string, const std::string& startDelimiter, const std::string& endDelimiter, bool keepDelimiter = false);
		std::string extractString(const std::string& _string, const std::string& startDelimiter, const std::string& endDelimiter, bool keepDelimiter = false);

		std::string join(const std::vector<std::string>& items, const std::string& separator);
		int compareIgnoreCase(const std::string& name1, const std::string& name2);
		std::string proper(const std::string& _string);
		std::string removeHtmlTags(const std::string& html);
		bool containsIgnoreCase(const std::string& _string, const std::string& _what);
		bool containsIgnoreCasePinyin(const std::string& _string, const std::string& _what);
		bool startsWithIgnoreCase(const std::string& name1, const std::string& name2);

		int toInteger(const std::string& string);
		float toFloat(const std::string& string);
		double toDouble(const std::string& string);
		bool toBoolean(const std::string& string);

		std::string decodeXmlString(const std::string& string);
		std::string toHexString(unsigned int color);
		unsigned int fromHexString(const std::string& string);

		std::string padLeft(const std::string& data, const size_t& totalWidth, const char& padding);

		int occurs(const std::string& str, char target);
		bool isPrintableChar(char c);

		// for Korean text input
		enum KoreanCharType : unsigned int
		{
			NONE = 0,
			JAEUM = 1,
			MOEUM = 2,
		};
		bool isKorean(const unsigned int uni);
		bool isKorean(const char* _string, bool checkFirstChar = true);
		KoreanCharType getKoreanCharType(const char* _string);
		bool splitHangulSyllable(const char* input, const char** chosung, const char** joongsung = nullptr, const char** jongsung = nullptr);
		void koreanTextInput(const char* text, std::string& componentText, unsigned int& componentCursor);
		// end Korean text input

	}   // namespace String

}   // namespace Reference

#define WINSTRINGW(x) x

#endif   // ES_REFERENCE_STRING_UTIL_H
