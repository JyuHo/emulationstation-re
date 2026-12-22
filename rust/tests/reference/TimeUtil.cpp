#include "TimeUtil.h"
#include "StringUtil.h"
#include "LocaleES.h"
#include "Settings.h"

#if defined(__linux__)
#include <langinfo.h>
#endif

namespace Reference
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
			// Appends value as exactly count decimal digits, zero-padded on the left.
			void appendDigits(std::string& out, int value, int count)
			{
				std::string digits(count, '0');
				for (int i = count - 1; i >= 0; --i, value /= 10)
					digits[i] = (char)('0' + value % 10);
				out += digits;
			}

			// Appends the field of one strftime specifier (%Y %y %m %d %H %I %M %S %p); others print nothing.
			void appendField(std::string& out, const tm& t, char spec)
			{
				switch (spec)
				{
				case 'Y':
					appendDigits(out, t.tm_year + 1900, 4);
					break;
				case 'y':
					appendDigits(out, (t.tm_year + 1900) % 100, 2);
					break;
				case 'm':
					appendDigits(out, t.tm_mon + 1, 2);
					break;
				case 'd':
					appendDigits(out, t.tm_mday, 2);
					break;
				case 'H':
					appendDigits(out, t.tm_hour, 2);
					break;
				case 'I':
					appendDigits(out, (t.tm_hour + 11) % 12 + 1, 2);
					break;
				case 'M':
					appendDigits(out, t.tm_min, 2);
					break;
				case 'S':
					appendDigits(out, t.tm_sec, 2);
					break;
				case 'p':
					out += t.tm_hour < 12 ? "AM" : "PM";
					break;
				default:
					break;
				}
			}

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

		// A small strftime() for the specifiers appendField() knows, in local time. Every number
		// is zero-padded and AM/PM stays in English, whatever the C locale says; an unknown
		// specifier prints nothing and a lone '%' at the end of the format is dropped.
		std::string timeToString(const time_t& _time, const std::string& _format)
		{
			const tm timeStruct = *localtime(&_time);
			std::string out;

			for (size_t i = 0; i < _format.size(); ++i)
			{
				if (_format[i] != '%')
					out += _format[i];
				else if (++i < _format.size())
					appendField(out, timeStruct, _format[i]);
			}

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

			const long d = seconds / 86400;
			long h = (seconds / 3600) % 24;
			const long m = (seconds / 60) % 60;
			const long s = seconds % 60;

			if (asTime)
			{
				if (d > 0)
					return Reference::String::format("%02d %02d:%02d:%02d", (int)d, (int)h, (int)m, (int)s);
				if (h > 0)
					return Reference::String::format("%02d:%02d:%02d", (int)h, (int)m, (int)s);
				return Reference::String::format("%02d:%02d", (int)m, (int)s);
			}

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

			const Reference::Time::DateTime now(Reference::Time::now());
			const Reference::Time::Duration dur(now.getTime() - _time);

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
			tm timeStruct{};   // tm_mday 0: mktime() turns it into the last day of the month before tm_mon
			timeStruct.tm_mon = _month;
			timeStruct.tm_year = _year - 1900;
			timeStruct.tm_isdst = -1;
			mktime(&timeStruct);

			return timeStruct.tm_mday;

		}   // daysInMonth

		int daysInYear(const int _year)
		{
			tm timeStruct{};   // January 0 of the next year: mktime() turns it into December 31st of _year
			timeStruct.tm_year = _year - 1900 + 1;
			timeStruct.tm_isdst = -1;
			mktime(&timeStruct);

			return timeStruct.tm_yday + 1;

		}   // daysInYear

	}   // namespace Time

}   // namespace Reference
