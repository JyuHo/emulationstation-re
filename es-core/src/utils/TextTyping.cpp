#include "utils/TextTyping.h"

#include "utils/StringUtil.h"

#include <cstring>

namespace
{
	const size_t KOREAN_SIZE = 3;   // bytes of a Korean character

	bool joinsPrevious(const char* typed, const std::string& text, size_t cursor)
	{
		return Utils::String::getKoreanCharType(typed) != Utils::String::KoreanCharType::NONE && cursor >= KOREAN_SIZE &&
		    Utils::String::isKorean(text.substr(cursor - KOREAN_SIZE, KOREAN_SIZE).c_str());
	}
}   // namespace

void Utils::TextTyping::type(const char* typed, std::string& text, unsigned int& cursor)
{
	if (typed[0] == '\b')
	{
		const size_t start = Utils::String::prevCursor(text, cursor);
		text.erase(start, cursor - start);
		cursor = static_cast<unsigned int>(start);
	}
	else if (joinsPrevious(typed, text, cursor))
		Utils::String::koreanTextInput(typed, text, cursor);
	else
	{
		text.insert(cursor, typed);
		cursor += static_cast<unsigned int>(strlen(typed));
	}
}
