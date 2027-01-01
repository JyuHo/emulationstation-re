#include "utils/TimeUtil.h"
#include "utils/RustText.h"
#include "LocaleES.h"
#include "Settings.h"
#include "es_rust_time_util.h"

#if defined(__linux__)
#include <langinfo.h>
#endif

#include <string_view>

namespace Utils
{
	namespace Time
	{
		namespace
		{
			void giveText(void* out, EsAppend append, const std::string& text)
			{
				append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
			}

			void giveCString(void* out, EsAppend append, const char* text)
			{
				if (text != nullptr)
					giveText(out, append, text);
			}

			// The translated phrases and counts of the durations, as gettext gives them.
			void appendPhrase(void*, EsTimePhrase phrase, void* out, EsAppend append)
			{
				switch (phrase)
				{
				case EsTimePhrase::Never:
					giveText(out, append, _("never"));
					break;
				case EsTimePhrase::Days:
					giveText(out, append, _("%d d"));
					break;
				case EsTimePhrase::Hours:
					giveText(out, append, _("%d h"));
					break;
				case EsTimePhrase::Minutes:
					giveText(out, append, _("%d mn"));
					break;
				case EsTimePhrase::Seconds:
					giveText(out, append, _("%d sec"));
					break;
				}
			}

			void appendElapsed(void*, EsElapsedUnit unit, uint32_t count, void* out, EsAppend append)
			{
				switch (unit)
				{
				case EsElapsedUnit::Year:
					giveCString(out, append, ngettext("%d year ago", "%d years ago", count));
					break;
				case EsElapsedUnit::Day:
					giveCString(out, append, ngettext("%d day ago", "%d days ago", count));
					break;
				case EsElapsedUnit::Hour:
					giveCString(out, append, ngettext("%d hour ago", "%d hours ago", count));
					break;
				case EsElapsedUnit::Minute:
					giveCString(out, append, ngettext("%d minute ago", "%d minutes ago", count));
					break;
				case EsElapsedUnit::Second:
					giveCString(out, append, ngettext("%d second ago", "%d seconds ago", count));
					break;
				}
			}

			const EsTimeTextOps& timeTexts()
			{
				static const EsTimeTextOps ops = { nullptr, appendPhrase, appendElapsed };
				return ops;
			}
		}   // namespace

		// Locale-aware date/time formatting and calendar helpers. The system
		// format comes from nl_langinfo(D_FMT); explicit formats fall back to a
		// 12/24-hour aware default. DateTime itself lives in TimeUtilDateTime.cpp.
		// The result is cached per includeHours value: the locale does not change while ES runs.
		// Note that the locale's D_FMT has no time part, even when includeHours is true.
		std::string getSystemDateFormat(bool includeHours)
		{
			static std::string cached[2];
			std::string& value = cached[includeHours ? 1 : 0];
			if (!value.empty())
				return value;

#if defined(__linux__)
			const char* date = nl_langinfo(D_FMT);
#else
			const char* date = nullptr;
#endif
			es_time_system_date_format(Utils::RustText::view(date != nullptr ? std::string_view(date) : std::string_view()), includeHours, Settings::ClockMode12(),
			    &value, RustText::append);
			return value;
		}

		// A small strftime() for %Y %y %m %d %H %I %M %S %p, in local time. Every number
		// is zero-padded and AM/PM stays in English, whatever the C locale says; an unknown
		// specifier prints nothing and a lone '%' at the end of the format is dropped.
		std::string timeToString(const time_t& _time, const std::string& _format)
		{
			const tm t = *localtime(&_time);
			std::string out;
			es_date_format({ t.tm_year, t.tm_mon, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec }, RustText::view(_format), &out, RustText::append);
			return out;
		}

		// Turns a number of seconds into a human readable string. 0 is "never".
		// asTime gives a clock: "mm:ss", "hh:mm:ss" from one hour, "dd hh:mm:ss" from one day.
		// Otherwise a translated duration, without the seconds once there is a minute:
		// "45 sec", "12 mn", "3 h 5 mn", "26 h" for a single day, "4 d 2 h 30 mn" from two days.
		std::string secondsToString(const long seconds, bool asTime)
		{
			std::string text;
			es_time_seconds_to_string(seconds, asTime, &timeTexts(), &text, RustText::append);
			return text;
		}

		// "3 days ago" style text for a past time, in its largest unit (years count 365 days).
		// 0 and -1 are the unset values of the gamelist and read "never".
		std::string getElapsedSinceString(const time_t& _time)
		{
			std::string text;
			es_time_elapsed_since(static_cast<int64_t>(Utils::Time::now()), static_cast<int64_t>(_time), &timeTexts(), &text, RustText::append);
			return text;
		}

		int daysInMonth(const int _year, const int _month)
		{
			return es_days_in_month(_year, _month);
		}

		int daysInYear(const int _year)
		{
			return es_days_in_year(_year);
		}

	}   // namespace Time

}   // namespace Utils
