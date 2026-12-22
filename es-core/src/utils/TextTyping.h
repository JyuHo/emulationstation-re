#pragma once
#ifndef ES_CORE_UTILS_TEXT_TYPING_H
#define ES_CORE_UTILS_TEXT_TYPING_H

#include <string>

namespace Utils
{
	namespace TextTyping
	{
		// Types into a text at its cursor, which is a position in bytes. "\b" erases the character before
		// the cursor, and a Korean letter joins the one before it. Anything else is inserted: an input method
		// sends whole syllables or words at once.
		void type(const char* typed, std::string& text, unsigned int& cursor);
	}   // namespace TextTyping
}   // namespace Utils

#endif   // ES_CORE_UTILS_TEXT_TYPING_H
