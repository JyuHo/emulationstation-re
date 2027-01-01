#pragma once
#ifndef ES_RUST_TIME_UTIL_H
#define ES_RUST_TIME_UTIL_H

// Part of es_rust.h: the readable dates and durations of Utils::Time (es-utils/src/time.rs).
// C++ reads the locale, the clock and gettext; the rules and the formatting are here.

#include "es_rust_text.h"

extern "C"
{
	// A text of a duration that gettext translates
	enum class EsTimePhrase : uint8_t
	{
		Never = 0,   // "never"
		Days,        // "%d d"
		Hours,       // "%d h"
		Minutes,     // "%d mn"
		Seconds,     // "%d sec"
	};
	enum class EsElapsedUnit : uint8_t
	{
		Year = 0,   // ngettext("%d year ago", "%d years ago", count)
		Day,        // ngettext("%d day ago", "%d days ago", count)
		Hour,       // ngettext("%d hour ago", "%d hours ago", count)
		Minute,     // ngettext("%d minute ago", "%d minutes ago", count)
		Second,     // ngettext("%d second ago", "%d seconds ago", count)
	};
	// Give the translated text through append; the count is the one of ngettext
	typedef void (*EsTimePhraseText)(void* context, EsTimePhrase phrase, void* out, EsAppend append);
	typedef void (*EsTimeElapsedText)(void* context, EsElapsedUnit unit, uint32_t count, void* out, EsAppend append);
	struct EsTimeTextOps
	{
		void* context;
		EsTimePhraseText phrase;
		EsTimeElapsedText elapsed;
	};

	// The date format of the locale, or the default one when the locale has none
	void es_time_system_date_format(EsText localeFormat, bool includeHours, bool clockMode12, void* out, EsAppend append);
	// "never", a clock or a translated duration; 0 is "never"
	void es_time_seconds_to_string(int64_t seconds, bool asTime, const EsTimeTextOps* ops, void* out, EsAppend append);
	// "3 days ago"; 0 and -1 are "never"
	void es_time_elapsed_since(int64_t now, int64_t time, const EsTimeTextOps* ops, void* out, EsAppend append);
}

#endif   // ES_RUST_TIME_UTIL_H
