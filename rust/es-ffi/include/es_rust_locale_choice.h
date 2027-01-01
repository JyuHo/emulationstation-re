#pragma once
#ifndef ES_RUST_LOCALE_CHOICE_H
#define ES_RUST_LOCALE_CHOICE_H

// Part of es_rust.h: the language and the locales that ES chooses (es-utils/src/language.rs).
// C++ reads the environment, the system locale and gettext; the decisions are here.

#include "es_rust_text.h"

extern "C"
{
	// Whether a locale leaves gettext without translations ("C", "POSIX", "C."...)
	bool es_locale_is_untranslated(EsText locale);

	// The language of the environment on Unix: LANGUAGE, LC_ALL, LC_MESSAGES, LANG in this order
	void es_locale_unix_language(EsText language, EsText lcAll, EsText lcMessages, EsText lang, void* out, EsAppend append);

	// The language of Windows: LANGUAGE when it is set, else the locale name of the user ("fr-FR" -> "fr_FR")
	void es_locale_windows_language(EsText language, EsText userLocale, void* out, EsAppend append);

	// The language of the texts: the setting when it is not empty, else the one of the system
	void es_locale_choose_language(EsText setting, EsText system, void* out, EsAppend append);

	// Whether the language is written from right to left
	bool es_locale_is_rtl(EsText language);
}

#endif   // ES_RUST_LOCALE_CHOICE_H
