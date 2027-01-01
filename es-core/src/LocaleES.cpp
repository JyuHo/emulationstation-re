#include "LocaleES.h"
#include <iostream>

#define PACKAGE_LANG "emulationstation2"


#include "SystemConf.h"
#include "SystemLocale.h"
#include "es_rust_locale_choice.h"
#include "utils/Environment.h"
#include "utils/RustText.h"

std::string EsLocale::default_LANGUAGE = "";

std::string EsLocale::changeLocale(const std::string& locale) {
	char *clocale = NULL;

	if (locale != "") {
		// this var is looked by gettext in priority (and it is set on most environment, then change it to change the lang)
		Utils::setEnvironment("LANGUAGE", locale);
	}
	else {
		Utils::setEnvironment("LANGUAGE", default_LANGUAGE);
	}

	clocale = setlocale(LC_CTYPE, "");
	clocale = SystemLocale::messagesFor(language());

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

const std::string& EsLocale::language()
{
	static const std::string chosen = SystemConf::getInstance()->get("system.language");
	static const std::string current = []
	{
		std::string value;
		const std::string system = chosen.empty() ? SystemLocale::language() : chosen;
		es_locale_choose_language(Utils::RustText::view(chosen), Utils::RustText::view(system), &value, Utils::RustText::append);
		return value;
	}();
	return current;
}

const bool EsLocale::isRTL()
{
	return es_locale_is_rtl(Utils::RustText::view(language()));
}
