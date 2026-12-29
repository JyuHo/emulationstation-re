// The language of Windows. gettext finds the texts with the LANGUAGE variable only.
#include "SystemLocale.h"

#include "utils/Environment.h"
#include "windows/WindowsText.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstdlib>

// "fr-FR" for Windows, "fr_FR" here
std::string SystemLocale::language()
{
	const char* asked = getenv("LANGUAGE");
	std::string value = asked != nullptr ? asked : "";
	if (value.empty())
	{
		std::array<wchar_t, LOCALE_NAME_MAX_LENGTH> name{};
		if (GetUserDefaultLocaleName(name.data(), static_cast<int>(name.size())) > 0)
			value = Windows::toUtf8(name.data());
		std::ranges::replace(value, '-', '_');
	}
	value.resize(std::min(value.size(), value.find(':')));
	return value.empty() ? "en_US" : value;
}

char* SystemLocale::messagesFor(const std::string& language)
{
	static std::string current;
	Utils::setEnvironment("LANGUAGE", language);
	current = language;
	return current.data();
}
