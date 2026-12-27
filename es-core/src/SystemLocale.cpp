// The language and the locales of the system.
//
// gettext reads the LANGUAGE variable to choose a translation, but only when the current locale is
// a real one. A system can have the "C" locale, or ask for a locale that was never generated: any
// other locale of the system then does the job, since LANGUAGE is what chooses the texts.
#include "SystemLocale.h"

#include <algorithm>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
	bool isUntranslated(const char* locale)
	{
		const std::string name = locale != nullptr ? locale : "C";
		return name == "C" || name == "POSIX" || name.compare(0, 2, "C.") == 0;
	}

	char* anyOther()
	{
		FILE* list = popen("locale -a 2>/dev/null", "r");   // NOLINT(cert-env33-c)
		if (list == nullptr)
			return nullptr;

		char* found = nullptr;
		char line[128];
		while (found == nullptr && fgets(line, sizeof(line), list) != nullptr)
		{
			line[strcspn(line, "\n")] = 0;
			if (!isUntranslated(line))
				found = setlocale(LC_MESSAGES, line);
		}
		pclose(list);
		return found;
	}
}   // namespace

// The variables are read in the order of gettext
std::string SystemLocale::language()
{
	std::string value;
	for (const char* name : { "LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG" })
	{
		const char* found = getenv(name);
		if (value.empty() && found != nullptr)
			value = found;
	}

	value.resize(std::min(value.size(), value.find_first_of(":.@")));
	return value.empty() || isUntranslated(value.c_str()) ? "en_US" : value;
}

char* SystemLocale::messagesFor(const std::string& language)
{
	char* asked = setlocale(LC_MESSAGES, "");
	if (!isUntranslated(asked) || language == "en_US")
		return asked;

	setenv("LANGUAGE", language.c_str(), 1);
	char* other = anyOther();
	return other != nullptr ? other : setlocale(LC_MESSAGES, "");
}
