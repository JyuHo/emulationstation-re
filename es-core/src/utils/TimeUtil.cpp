#include "utils/TimeUtil.h"
#include "utils/RustText.h"
#include "LocaleES.h"
#include "Settings.h"

#if defined(__linux__)
#include <langinfo.h>
#endif

namespace Utils
{
	namespace Time
	{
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
			if (date)
				value = date;
#endif

			if (value.empty() && !includeHours)
				value = "%m/%d/%Y";
			else if (value.empty())
				value = Settings::ClockMode12() ? "%m/%d/%Y %I:%M %p" : "%m/%d/%Y %H:%M";

			return value;
		}

		namespace
		{
			// Formats one count with a translated printf format such as "%d h".
			std::string formatCount(const char* format, long count)
			{
				char buf[256];
				snprintf(buf, sizeof(buf), _(format).c_str(), (int)count);
				return buf;
			}

			std::string formatElapsed(const char* singular, const char* plural, unsigned int count)
			{
				char buf[256];
				snprintf(buf, sizeof(buf), ngettext(singular, plural, count), count);
				return buf;
			}
		}   // namespace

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
			if (seconds == 0)
				return _("never");

			if (asTime)
			{
				std::string clock;
				es_duration_clock(seconds, &clock, RustText::append);
				return clock;
			}

			const long d = seconds / 86400;
			long h = (seconds / 3600) % 24;
			const long m = (seconds / 60) % 60;
			const long s = seconds % 60;

			// Days are shown from two on; a single day is folded into the hours ("26 h").
			std::string text = d > 1 ? formatCount("%d d", d) : "";
			if (d <= 1)
				h += d * 24;
			if (h > 0)
				text += (text.empty() ? "" : " ") + formatCount("%d h", h);
			if (m > 0)
				text += (text.empty() ? "" : " ") + formatCount("%d mn", m);

			return text.empty() ? formatCount("%d sec", s) : text;
		}

		// "3 days ago" style text for a past time, in its largest unit (years count 365 days).
		// 0 and -1 are the unset values of the gamelist and read "never".
		std::string getElapsedSinceString(const time_t& _time)
		{
			if (_time == 0 || _time == -1)
				return _("never");

			const Utils::Time::DateTime now(Utils::Time::now());
			const Utils::Time::Duration dur(now.getTime() - _time);

			if (dur.getDays() > 365)
				return formatElapsed("%d year ago", "%d years ago", dur.getDays() / 365);
			if (dur.getDays() > 0)
				return formatElapsed("%d day ago", "%d days ago", dur.getDays());
			if (dur.getHours() > 0)
				return formatElapsed("%d hour ago", "%d hours ago", dur.getHours());
			if (dur.getMinutes() > 0)
				return formatElapsed("%d minute ago", "%d minutes ago", dur.getMinutes());
			return formatElapsed("%d second ago", "%d seconds ago", dur.getSeconds());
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
