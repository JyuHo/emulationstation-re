#pragma once

#include <string>

// What the system says about its language, for LocaleES
namespace SystemLocale
{
	// The language of the environment: "fr_FR" for "fr_FR.UTF-8:en", "en_US" when there is none
	std::string language();

	// Sets the locale of the messages: the one the system asks for or, when gettext would translate
	// nothing with it, any other one of the system. Null when there is none.
	char* messagesFor(const std::string& language);
}   // namespace SystemLocale
