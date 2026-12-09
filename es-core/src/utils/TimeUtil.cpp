#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"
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
		std::string getSystemDateFormat(bool includeHours)
		{
			static std::string value;
			if (!includeHours && !value.empty())
				return value;

			static std::string valueWithHours;
			if (includeHours && !valueWithHours.empty())
				return valueWithHours;

			std::string ret;

#if defined(__linux__)
			char* date = nl_langinfo(D_FMT);
			if (date)
				ret = date;
#endif

			if (ret.empty())
			{
				if (includeHours)
				{
					if (Settings::ClockMode12())
						ret = "%m/%d/%Y %I:%M %p";
					else
						ret = "%m/%d/%Y %H:%M";
				}
				else
					ret = "%m/%d/%Y";
			}

			if (includeHours)
				valueWithHours = ret;
			else
				value = ret;

			return ret;
		}

		std::string timeToString(const time_t& _time, const std::string& _format)
		{
			const char* f = _format.c_str();
			const tm timeStruct = *localtime(&_time);
			char buf[256] = { '\0' };
			char* s = buf;

			while (*f)
			{
				if (*f == '%')
				{
					++f;

					switch (*f++)
					{
					case 'Y':   // The year, including the century (1900)
					{
						const int year = timeStruct.tm_year + 1900;
						*s++ = (char)((year - (year % 1000)) / 1000) + '0';
						*s++ = (char)(((year % 1000) - (year % 100)) / 100) + '0';
						*s++ = (char)(((year % 100) - (year % 10)) / 10) + '0';
						*s++ = (char)(year % 10) + '0';
					}
					break;

					case 'y':   // The year, without the century
					{
						const int year = timeStruct.tm_year + 1900;
						*s++ = (char)(((year % 100) - (year % 10)) / 10) + '0';
						*s++ = (char)(year % 10) + '0';
					}
					break;

					case 'm':   // The month number [00,11]
					{
						const int mon = timeStruct.tm_mon + 1;
						*s++ = (char)(mon / 10) + '0';
						*s++ = (char)(mon % 10) + '0';
					}
					break;

					case 'd':   // The day of the month [01,31]
					{
						*s++ = (char)(timeStruct.tm_mday / 10) + '0';
						*s++ = (char)(timeStruct.tm_mday % 10) + '0';
					}
					break;

					case 'H':   // The hour (24-hour clock) [00,23]
					{
						*s++ = (char)(timeStruct.tm_hour / 10) + '0';
						*s++ = (char)(timeStruct.tm_hour % 10) + '0';
					}
					break;

					case 'I':   // The hour (12-hour clock) [01,12]
					{
						int h = timeStruct.tm_hour;
						if (h >= 12)
							h -= 12;
						if (h == 0)
							h = 12;

						*s++ = (char)(h / 10) + '0';
						*s++ = (char)(h % 10) + '0';
					}
					break;

					case 'p':   // AM / PM
					{
						*s++ = timeStruct.tm_hour < 12 ? 'A' : 'P';
						*s++ = 'M';
					}
					break;

					case 'M':   // The minute [00,59]
					{
						*s++ = (char)(timeStruct.tm_min / 10) + '0';
						*s++ = (char)(timeStruct.tm_min % 10) + '0';
					}
					break;

					case 'S':   // The second [00,59]
					{
						*s++ = (char)(timeStruct.tm_sec / 10) + '0';
						*s++ = (char)(timeStruct.tm_sec % 10) + '0';
					}
					break;
					}
				}
				else
				{
					*s++ = *f++;
				}

				*s = '\0';
			}

			return std::string(buf);

		}   // timeToString

		// transforms a number of seconds into a human readable string
		std::string secondsToString(const long seconds, bool asTime)
		{
			if (seconds == 0)
				return _("never");

			if (asTime)
			{
				int d = 0, h = 0, m = 0, s = 0;
				d = seconds / 86400;
				h = (seconds / 3600) % 24;
				m = (seconds / 60) % 60;
				s = seconds % 60;

				if (d > 0)
					return Utils::String::format("%02d %02d:%02d:%02d", d, h, m, s);
				else if (h > 0)
					return Utils::String::format("%02d:%02d:%02d", h, m, s);

				return Utils::String::format("%02d:%02d", m, s);
			}

			char buf[256];

			int d = 0, h = 0, m = 0, s = 0;
			d = seconds / 86400;
			h = (seconds / 3600) % 24;
			m = (seconds / 60) % 60;
			s = seconds % 60;
			if (d > 1)
			{
				snprintf(buf, 256, _("%d d").c_str(), d);
				if (h > 0)
				{
					std::string days(buf);
					snprintf(buf, 256, _("%d h").c_str(), h);
					if (m > 0)
					{
						std::string hours(buf);
						snprintf(buf, 256, _("%d mn").c_str(), m);
						return days + " " + hours + " " + std::string(buf);
					}
					return days + " " + std::string(buf);
				}
				else if (m > 0)
				{
					std::string days(buf);
					snprintf(buf, 256, _("%d mn").c_str(), m);
					return days + " " + std::string(buf);
				}
			}
			else if (h > 0 || d > 0)
			{
				if (d > 0)
					h += d * 24;

				snprintf(buf, 256, _("%d h").c_str(), h);
				if (m > 0)
				{
					std::string hours(buf);
					snprintf(buf, 256, _("%d mn").c_str(), m);
					return hours + " " + std::string(buf);
				}
			}
			else if (m > 0)
				snprintf(buf, 256, _("%d mn").c_str(), m);
			else
				snprintf(buf, 256, _("%d sec").c_str(), s);

			return std::string(buf);
		}

		std::string getElapsedSinceString(const time_t& _time)
		{
			if (_time == 0 || _time == -1)
				return _("never");

			Utils::Time::DateTime now(Utils::Time::now());
			Utils::Time::Duration dur(now.getTime() - _time);

			char buf[256];

			if (dur.getDays() > 365)
			{
				unsigned int years = dur.getDays() / 365;
				snprintf(buf, 256, ngettext("%d year ago", "%d years ago", years), years);
			}
			else if (dur.getDays() > 0)
				snprintf(buf, 256, ngettext("%d day ago", "%d days ago", dur.getDays()), dur.getDays());
			else if (dur.getDays() > 0)
				snprintf(buf, 256, ngettext("%d day ago", "%d days ago", dur.getDays()), dur.getDays());
			else if (dur.getHours() > 0)
				snprintf(buf, 256, ngettext("%d hour ago", "%d hours ago", dur.getHours()), dur.getHours());
			else if (dur.getMinutes() > 0)
				snprintf(buf, 256, ngettext("%d minute ago", "%d minutes ago", dur.getMinutes()), dur.getMinutes());
			else
				snprintf(buf, 256, ngettext("%d second ago", "%d seconds ago", dur.getSeconds()), dur.getSeconds());

			return std::string(buf);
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

}   // namespace Utils
