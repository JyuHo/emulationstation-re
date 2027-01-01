// The language and the locales of the system.
//
// gettext reads the LANGUAGE variable to choose a translation, but only when the current locale is
// a real one. A system can have the "C" locale, or ask for a locale that was never generated: any
// other locale of the system then does the job, since LANGUAGE is what chooses the texts.
#include "SystemLocale.h"

#include "es_rust_locale_choice.h"
#include "utils/RustText.h"

#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>

namespace
{
	EsText environment(const char* name)
	{
		const char* found = getenv(name);
		return Utils::RustText::view(found != nullptr ? std::string_view(found) : std::string_view());
	}

	bool isUntranslated(const char* locale)
	{
		const std::string_view name = locale != nullptr ? locale : "C";
		return es_locale_is_untranslated(Utils::RustText::view(name));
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
	es_locale_unix_language(environment("LANGUAGE"), environment("LC_ALL"), environment("LC_MESSAGES"), environment("LANG"), &value,
	    Utils::RustText::append);
	return value;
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
