#include "LocaleES.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>

#define PACKAGE_LANG "emulationstation2"


#include "SystemConf.h"

std::string EsLocale::default_LANGUAGE = "";

// gettext translates nothing in the "C" locale, nor when the system does not have the locale it asks for
static bool isUntranslated(const char* locale)
{
	return locale == nullptr || strcmp(locale, "C") == 0 || strncmp(locale, "C.", 2) == 0 || strcmp(locale, "POSIX") == 0;
}

// Any locale of the system will do: LANGUAGE is what chooses the translation
static char* useAnyLocale()
{
	setenv("LANGUAGE", EsLocale::language().c_str(), 1);

	char* found = nullptr;
	FILE* list = popen("locale -a 2>/dev/null", "r");   // NOLINT(cert-env33-c)
	if (list != nullptr)
	{
		char line[128];
		while (found == nullptr && fgets(line, sizeof(line), list) != nullptr)
		{
			line[strcspn(line, "\n")] = 0;
			if (!isUntranslated(line))
				found = setlocale(LC_MESSAGES, line);
		}
		pclose(list);
	}

	return found != nullptr ? found : setlocale(LC_MESSAGES, "C");
}

std::string EsLocale::changeLocale(const std::string& locale) {
	char *clocale = NULL;

	if (locale != "") {
		// this var is looked by gettext in priority (and it is set on most environment, then change it to change the lang)
		if (setenv("LANGUAGE", locale.c_str(), 1) != 0) { /* hum, ok */ }
	}
	else {
		if (setenv("LANGUAGE", default_LANGUAGE.c_str(), 1) != 0) { /* hum, ok */ }
	}

	clocale = setlocale(LC_CTYPE, "");
	clocale = setlocale(LC_MESSAGES, "");

	if (isUntranslated(clocale) && language() != "en_US")
	{
		clocale = useAnyLocale();
	}

	if (clocale == NULL) {
		return "";
	}

	return clocale;
}

std::string EsLocale::init(std::string locale, std::string path) {
#ifdef HAVE_INTL
	std::string nlocale;
	char* btd;
	char* cs;
	char* envv;

	envv = getenv("LANGUAGE");
	if (envv != NULL) {
		default_LANGUAGE = envv;
	}

	nlocale = changeLocale(locale);

	if (nlocale == "") {
		return locale;
	}

	textdomain(PACKAGE_LANG);
	if ((btd = bindtextdomain(PACKAGE_LANG, path.c_str())) == NULL) {
		return "";
	}

	cs = bind_textdomain_codeset(PACKAGE_LANG, "UTF-8");

	if (cs == NULL) {
		/* outch not enough memory, no real thing to do */
		return locale;
	}

	return nlocale;

#endif
	return "";
}

// "fr_FR" for "fr_FR.UTF-8:en", in the order of gettext
static std::string systemLanguage()
{
	for (const char* name : { "LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG" })
	{
		const char* value = getenv(name);
		if (value == nullptr || *value == 0)
			continue;

		const std::string text = value;
		const std::string found = text.substr(0, text.find_first_of(":.@"));
		return found.empty() || found == "C" || found == "POSIX" ? "en_US" : found;
	}

	return "en_US";
}

const std::string& EsLocale::language()
{
	static const std::string current = []
	{
		const std::string chosen = SystemConf::getInstance()->get("system.language");
		return chosen.empty() ? systemLanguage() : chosen;
	}();
	return current;
}

const bool EsLocale::isRTL()
{
	return language().find("ar") == 0 || language().find("he") == 0;
}

