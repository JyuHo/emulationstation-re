// Compares the dates and durations computed in Rust, through Utils::Time, with the C++ code they
// replaced (reference/). Built with -DES_TESTS=ON, run with ctest.

#include "reference/TimeUtil.h"
#include "utils/TimeUtil.h"
#include "Settings.h"

#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

// The only thing of the settings the dates use
bool Settings::_ClockMode12 = false;

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line, const std::string& text)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for \"%s\"\n", __FILE__, line, expression, text.c_str());
	}

#define CHECK(x, text) check((x), #x, __LINE__, (text))
#define SAME(call, text) CHECK(Utils::Time::call == Reference::Time::call, (text))

	std::mt19937_64 generator(20261224);   // always the same data, so a failure can be reproduced

	long long between(long long low, long long high)
	{
		return low + (long long)(generator() % (unsigned long long)(high - low + 1));
	}

	const std::vector<std::string> FORMATS = {
		"%Y%m%dT%H%M%S", "%Y-%m-%dT%H:%M:%S", "%Y-%m-%d", "%Y", "%Y%m%d-%H%M%S", "%d/%m/%Y", "%m/%d/%Y", "%d.%m.%y",
		"%m/%d/%Y %I:%M %p", "%H:%M", "%I:%M %p", "%d/%m/%Y %H:%M:%S", "", "%", "%%", "a%qb%", "%p%Y", "\xC3\xA9 %Y"
	};

	bool sameTm(const tm& a, const tm& b)
	{
		return a.tm_year == b.tm_year && a.tm_mon == b.tm_mon && a.tm_mday == b.tm_mday && a.tm_hour == b.tm_hour && a.tm_min == b.tm_min && a.tm_sec == b.tm_sec && a.tm_isdst == b.tm_isdst;
	}

	// The old code read after the end of a text when a field was not whole. `position` is where it reads.
	bool readsAfterTheEnd(const std::string& text, const std::string& format)
	{
		size_t position = 0;
		size_t taken = 0;
		for (size_t i = 0; i < format.size() && taken < text.size(); ++i)
		{
			if (format[i] != '%')
			{
				++position;
				continue;
			}

			if (++i == format.size())
				return true;   // after the end of the format, this time

			const std::string fields = "YymdHIpMS";
			if (fields.find(format[i]) == std::string::npos)
				continue;

			const size_t width = format[i] == 'Y' ? 4 : 2;
			taken += width;
			if (taken <= text.size() && position + width > text.size())
				return true;
			if (format[i] != 'p')
				position += width;
		}
		return false;
	}

	int compared = 0;

	void testParse(const std::string& text, const std::string& format)
	{
		if (readsAfterTheEnd(text, format))
		{
			Utils::Time::stringToTime(text, format);   // must only not crash
			return;
		}

		++compared;
		SAME(stringToTime(text, format), text + "|" + format);
	}

	void testParsing()
	{
		for (const std::string text : { "", "0", "not-a-date-time", "00000000T000000", "19700101T010000", "1994", "1994-11", "1994-11-21", "1800", "0024", "99", "19941399T256199", "PM", "abcdefgh", "\xFF\xFE\x80\xC3\xA9" })
			for (const std::string& format : FORMATS)
				testParse(text, format);

		const std::string bytes = "00112233445566778899-/:T PAM\xC3\xA9";
		for (int i = 0; i < 200000; ++i)
		{
			const std::string& format = FORMATS[generator() % FORMATS.size()];
			// a real date, sometimes cut or damaged
			std::string text = Reference::Time::timeToString(between(0, 4102444800), format);
			if (i % 4 == 1 && !text.empty())
				text.resize(generator() % text.size());
			else if (i % 4 == 2 && !text.empty())
				text[generator() % text.size()] = bytes[generator() % bytes.size()];
			else if (i % 4 == 3)
				for (size_t count = text.size(), j = 0; j < count; ++j)
					text[j] = bytes[generator() % bytes.size()];

			testParse(text, format);
		}
		CHECK(compared > 150000, std::to_string(compared));
	}

	void testWriting()
	{
		for (int i = 0; i < 100000; ++i)
		{
			// from year 0 to year 9999
			const time_t time = i % 2 ? between(0, 4102444800) : between(-62135596800, 253402300799);
			for (const std::string& format : FORMATS)
				if (i < 20000 || &format == &FORMATS[0])
					SAME(timeToString(time, format), std::to_string(time) + "|" + format);

			const Utils::Time::DateTime date(time);
			const Reference::Time::DateTime old(time);
			CHECK(date.getTime() == old.getTime() && date.getIsoString() == old.getIsoString(), std::to_string(time));
			CHECK(sameTm(date.getTimeStruct(), old.getTimeStruct()), std::to_string(time));
			CHECK(Utils::Time::DateTime(date.getIsoString()).getTime() == Reference::Time::DateTime(old.getIsoString()).getTime(), old.getIsoString());
		}
		CHECK(Utils::Time::timeToString(0, std::string("a\0%Y", 4)) == Reference::Time::timeToString(0, std::string("a\0%Y", 4)), "zero");
	}

	void testCalendar()
	{
		for (int year = 1; year <= 3000; ++year)
		{
			SAME(daysInYear(year), std::to_string(year));
			for (int month = -14; month <= 27; ++month)
				SAME(daysInMonth(year, month), std::to_string(year) + "/" + std::to_string(month));
		}
	}

	void testDuration(long long seconds)
	{
		const std::string text = std::to_string(seconds);
		SAME(secondsToString((long)seconds, true), text);
		SAME(secondsToString((long)seconds, false), text);

		const Utils::Time::Duration duration((time_t)seconds);
		const Reference::Time::Duration old((time_t)seconds);
		CHECK(duration.getDays() == old.getDays() && duration.getHours() == old.getHours(), text);
		CHECK(duration.getMinutes() == old.getMinutes() && duration.getSeconds() == old.getSeconds(), text);
	}

	void testDurations()
	{
		for (long long seconds = -4000; seconds <= 200000; ++seconds)
			testDuration(seconds);
		for (int i = 0; i < 100000; ++i)
			testDuration(between(-10000000000, 10000000000));

		const time_t now = Reference::Time::now();
		for (long long ago : { 30LL, 90LL, 7000LL, 100000LL, 40000000LL, 90000000LL })
			SAME(getElapsedSinceString(now - (time_t)ago), std::to_string(ago));
		SAME(getElapsedSinceString(0), "0");
		SAME(getSystemDateFormat(), "format");
	}

	// What the old code got wrong
	void testIncompleteDates()
	{
		const auto iso = [](const char* text, const char* format)
		{
			return Utils::Time::timeToString(Utils::Time::stringToTime(text, format));
		};
		const char* format = "%Y-%m-%dT%H:%M:%S";
		CHECK(iso("1994-11-21", format) == "19941121T000000", "1994-11-21");
		CHECK(iso("1994-11-2", format) == "19941101T000000", "1994-11-2");
		CHECK(iso("1994-1", "%Y-%m-%d") == "19940101T000000", "1994-1");
	}
}

int main()
{
	// with and without summer time, on both sides of Greenwich and of the equator
	for (const char* zone : { "UTC0", "CET-1CEST,M3.5.0,M10.5.0/3", "EST5EDT,M3.2.0,M11.1.0", "<+1030>-10:30<+11>-11,M10.1.0,M4.1.0" })
	{
		setenv("TZ", zone, 1);
		tzset();
		testParsing();
		testWriting();
		testCalendar();
		testIncompleteDates();
	}
	testDurations();

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);

	return failures == 0 ? 0 : 1;
}
