// The language of Windows. gettext finds the texts with the LANGUAGE variable only.
#include "SystemLocale.h"

#include "es_rust_locale_choice.h"
#include "utils/Environment.h"
#include "utils/RustText.h"
#include "windows/WindowsText.h"

#include <windows.h>

#include <array>
#include <cstdlib>
#include <string_view>

// "fr-FR" for Windows, "fr_FR" here
std::string SystemLocale::language()
{
	const char* asked = getenv("LANGUAGE");
	std::string userLocale;
	if (asked == nullptr || asked[0] == '\0')
	{
		std::array<wchar_t, LOCALE_NAME_MAX_LENGTH> name{};
		if (GetUserDefaultLocaleName(name.data(), static_cast<int>(name.size())) > 0)
			userLocale = Windows::toUtf8(name.data());
	}
	std::string language;
	es_locale_windows_language(Utils::RustText::view(asked != nullptr ? std::string_view(asked) : std::string_view()),
	    Utils::RustText::view(userLocale), &language, Utils::RustText::append);
	return language;
}

char* SystemLocale::messagesFor(const std::string& language)
{
	static std::string current;
	Utils::setEnvironment("LANGUAGE", language);
	current = language;
	return current.data();
}
