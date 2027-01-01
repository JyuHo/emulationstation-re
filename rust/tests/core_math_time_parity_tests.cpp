// Compares the maths helpers, the readable durations and the language choices moved to Rust
// (es_rust_math.h, es_rust_time_util.h, es_rust_locale_choice.h) with the C++ rules they replaced.
// Built with -DES_TESTS=ON, run with ctest.

#include "SystemLocale.h"
#include "es_rust_locale_choice.h"
#include "es_rust_math.h"
#include "es_rust_time_util.h"
#include "math/Misc.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"

#include "LocaleES.h"
#include "Settings.h"

#include <algorithm>
#include <cmath>
#include <math.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(__linux__)
#include <langinfo.h>
#endif

// The only thing of the settings the dates use
bool Settings::_ClockMode12 = false;

namespace
{
	int failures = 0;

	void check(bool condition, const std::string& what)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "FAILED %s\n", what.c_str());
	}

	std::mt19937_64 generator(20270101);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned long long>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	EsText view(const std::string& text)
	{
		return Utils::RustText::view(text);
	}

	uint32_t bits(float value)
	{
		uint32_t out;
		std::memcpy(&out, &value, sizeof(out));
		return out;
	}

	bool sameFloat(float first, float second)
	{
		if (std::isnan(first) && std::isnan(second))
			return true;
		return bits(first) == bits(second);
	}

	float fromBits(uint32_t value)
	{
		float out;
		std::memcpy(&out, &value, sizeof(out));
		return out;
	}

	float randomFloatBits()
	{
		return fromBits(static_cast<uint32_t>(generator()));
	}

	float randomFinite()
	{
		const int64_t value = static_cast<int64_t>(generator() % 2000000001ULL) - 1000000000LL;
		return static_cast<float>(value) / 64.0f;
	}

	std::string randomBytes(size_t maxLength, bool withNul)
	{
		const char pool[] = { 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z',
			'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '_', '-', ':', '.', '@', '/', ' ', '\xC3', '\xA9', '\xFF' };
		std::string text;
		for (size_t length = static_cast<size_t>(below(18)); text.size() < length;)
			text.push_back(withNul && below(32) == 0 ? '\0' : pool[static_cast<size_t>(below(static_cast<int>(sizeof(pool))))]);
		return text;
	}

	// -------------------------------------------------------------------------------------------------
	// Old Math:: of es-core/src/math/Misc.cpp
	// -------------------------------------------------------------------------------------------------

	namespace OldMath
	{
		float min(float _num1, float _num2)
		{
			return (_num1 < _num2) ? _num1 : _num2;
		}

		float max(float _num1, float _num2)
		{
			return (_num1 > _num2) ? _num1 : _num2;
		}

		float clamp(float _min, float _max, float _num)
		{
			return max(min(_num, _max), _min);
		}

		float round(float _num)
		{
			return (float)(int)(_num + 0.5);
		}

		unsigned int rasterSize(float _size)
		{
			constexpr float maxSize = 65536.0f;
			const float size = ::fabsf(_size);
			if (!(size >= 0.5f))
				return 0;
			return size >= maxSize ? (unsigned int)maxSize : (unsigned int)::lroundf(size);
		}

		float lerp(float _start, float _end, float _fraction)
		{
			return (_start + ((_end - _start) * clamp(0, 1, _fraction)));
		}

		float smoothStep(float _left, float _right, float _x)
		{
			const float x = clamp(0, 1, (_x - _left) / (_right - _left));
			return x * x * (3 - (2 * x));
		}

		float smootherStep(float _left, float _right, float _x)
		{
			const float x = clamp(0, 1, (_x - _left) / (_right - _left));
			return x * x * x * (x * ((x * 6) - 15) + 10);
		}

		float easeOutCubic(float _t)
		{
			float f = lerp(0, 1.01, 1 - pow(1 - _t, 3));
			return f >= 1.0 ? 1.0 : f;
		}

		float easeOutQuint(float _t)
		{
			float f = lerp(0, 1.01, 1 - pow(1 - _t, 5));
			return f >= 1.0 ? 1.0 : f;
		}

		float easeOutExpo(float _t)
		{
			float f = lerp(0, 1.01, _t == 1 ? 1 : 1 - pow(2, -10 * _t));
			return f >= 1.0 ? 1.0 : f;
		}

		float bounce(float _delayTime, float _scrollTime, float _currentTime, float _scrollLength)
		{
			if (_currentTime < _delayTime)
				return 0;
			else if (_currentTime < (_delayTime + _scrollTime))
			{
				const float fraction = (_currentTime - _delayTime) / _scrollTime;
				return lerp(0.0f, _scrollLength, smootherStep(0, 1, fraction));
			}
			else if (_currentTime < (_delayTime + _scrollTime + _delayTime))
				return _scrollLength;
			else if (_currentTime < (_delayTime + _scrollTime + _delayTime + _scrollTime))
			{
				const float fraction = (_currentTime - _delayTime - _scrollTime - _delayTime) / _scrollTime;
				return lerp(_scrollLength, 0.0f, smootherStep(0, 1, fraction));
			}
			return 0;
		}

		float loop(float _delayTime, float _scrollTime, float _currentTime, float _scrollLength)
		{
			if (_currentTime < _delayTime)
				return 0;
			else if (_currentTime < (_delayTime + _scrollTime))
			{
				const float fraction = (_currentTime - _delayTime) / _scrollTime;
				return lerp(0.0f, _scrollLength, fraction);
			}
			return 0;
		}
	}   // namespace OldMath

	void testMath()
	{
		const float specials[] = { 0.0f, -0.0f, 1.0f, -1.0f, 0.5f, -0.5f, 0.25f, 0.4f, 0.49999997f, 2.5f, -1.5f,
			std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
			std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::max(), 65535.5f, 65536.0f, -65536.0f };
		for (float min : specials)
			for (float max : specials)
				for (float number : specials)
					check(sameFloat(Math::clamp(min, max, number), OldMath::clamp(min, max, number)), "clamp special");

		for (float start : specials)
			for (float end : specials)
				for (float fraction : specials)
				{
					check(sameFloat(Math::lerp(start, end, fraction), OldMath::lerp(start, end, fraction)), "lerp special");
					check(sameFloat(Math::smoothStep(start, end, fraction), OldMath::smoothStep(start, end, fraction)), "smoothStep special");
					check(sameFloat(Math::smootherStep(start, end, fraction), OldMath::smootherStep(start, end, fraction)), "smootherStep special");
				}

		for (float value : specials)
		{
			check(Math::rasterSize(value) == OldMath::rasterSize(value), "rasterSize special");
			check(sameFloat(Math::easeOutCubic(value), OldMath::easeOutCubic(value)), "easeOutCubic special");
			check(sameFloat(Math::easeOutQuint(value), OldMath::easeOutQuint(value)), "easeOutQuint special");
			check(sameFloat(Math::easeOutExpo(value), OldMath::easeOutExpo(value)), "easeOutExpo special");
			if (std::isfinite(value) && std::fabs(value) < 1e9f)
				check(sameFloat(Math::round(value), OldMath::round(value)), "round special");
		}

		for (int i = 0; i < 100000; ++i)
		{
			const float a = randomFloatBits();
			const float b = randomFloatBits();
			const float c = randomFloatBits();
			check(sameFloat(Math::clamp(a, b, c), OldMath::clamp(a, b, c)), "clamp random");
			check(Math::rasterSize(a) == OldMath::rasterSize(a), "rasterSize random");
			check(sameFloat(Math::lerp(a, b, c), OldMath::lerp(a, b, c)), "lerp random");
			check(sameFloat(Math::smoothStep(a, b, c), OldMath::smoothStep(a, b, c)), "smoothStep random");
			check(sameFloat(Math::smootherStep(a, b, c), OldMath::smootherStep(a, b, c)), "smootherStep random");
			check(sameFloat(Math::easeOutCubic(a), OldMath::easeOutCubic(a)), "easeOutCubic random");
			check(sameFloat(Math::easeOutQuint(a), OldMath::easeOutQuint(a)), "easeOutQuint random");
			check(sameFloat(Math::easeOutExpo(a), OldMath::easeOutExpo(a)), "easeOutExpo random");

			const float finite = randomFinite();
			check(sameFloat(Math::round(finite), OldMath::round(finite)), "round random");

			// Scroll times are bounded in practice; keep them finite for bit-exact checks
			const float delay = randomFinite() / 1000.0f;
			const float scroll = randomFinite() / 1000.0f;
			const float current = randomFinite() / 1000.0f;
			const float length = randomFinite() / 1000.0f;
			check(sameFloat(Math::Scroll::bounce(delay, scroll, current, length), OldMath::bounce(delay, scroll, current, length)), "scroll bounce random");
			check(sameFloat(Math::Scroll::loop(delay, scroll, current, length), OldMath::loop(delay, scroll, current, length)), "scroll loop random");
		}
	}

	// -------------------------------------------------------------------------------------------------
	// Old Utils::Time of es-core/src/utils/TimeUtil.cpp
	// -------------------------------------------------------------------------------------------------

	namespace OldTime
	{
		std::string systemDateFormat(const std::string& localeFormat, bool includeHours, bool clock12)
		{
			if (!localeFormat.empty())
				return localeFormat;
			if (!includeHours)
				return "%m/%d/%Y";
			return clock12 ? "%m/%d/%Y %I:%M %p" : "%m/%d/%Y %H:%M";
		}

		std::string systemDateFormatOld(bool includeHours)
		{
			std::string value;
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

		std::string formatCount(const char* format, long count)
		{
			char buf[256];
			std::snprintf(buf, sizeof(buf), _(format).c_str(), (int)count);
			return buf;
		}

		std::string formatElapsed(const char* singular, const char* plural, unsigned int count)
		{
			char buf[256];
			std::snprintf(buf, sizeof(buf), ngettext(singular, plural, count), count);
			return buf;
		}

		std::string formatCountTemplate(const std::string& format, long count)
		{
			char buf[256];
			std::snprintf(buf, sizeof(buf), format.c_str(), (int)count);
			return buf;
		}

		std::string clockText(long seconds)
		{
			const long d = seconds / 86400;
			const long h = (seconds / 3600) % 24;
			const long m = (seconds / 60) % 60;
			const long s = seconds % 60;
			char buf[64];
			if (d > 0)
				std::snprintf(buf, sizeof(buf), "%02d %02d:%02d:%02d", (int)d, (int)h, (int)m, (int)s);
			else if (h > 0)
				std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", (int)h, (int)m, (int)s);
			else
				std::snprintf(buf, sizeof(buf), "%02d:%02d", (int)m, (int)s);
			return buf;
		}

		std::string secondsToString(long seconds, bool asTime)
		{
			if (seconds == 0)
				return _("never");
			if (asTime)
				return clockText(seconds);

			const long d = seconds / 86400;
			long h = (seconds / 3600) % 24;
			const long m = (seconds / 60) % 60;
			const long s = seconds % 60;

			std::string text = d > 1 ? formatCount("%d d", d) : "";
			if (d <= 1)
				h += d * 24;
			if (h > 0)
				text += (text.empty() ? "" : " ") + formatCount("%d h", h);
			if (m > 0)
				text += (text.empty() ? "" : " ") + formatCount("%d mn", m);
			return text.empty() ? formatCount("%d sec", s) : text;
		}

		// The reference of old TimeUtil.cpp, with the now time passed for determinism.
		std::string elapsedSince(time_t now, time_t time)
		{
			if (time == 0 || time == -1)
				return _("never");
			const time_t current = now < 0 ? 0 : now;
			const unsigned int total = static_cast<unsigned int>(current - time);
			const unsigned int days = total / 86400;
			const unsigned int hours = (total / 3600) % 24;
			const unsigned int minutes = (total / 60) % 60;
			const unsigned int seconds = total % 60;
			if (days > 365)
				return formatElapsed("%d year ago", "%d years ago", days / 365);
			if (days > 0)
				return formatElapsed("%d day ago", "%d days ago", days);
			if (hours > 0)
				return formatElapsed("%d hour ago", "%d hours ago", hours);
			if (minutes > 0)
				return formatElapsed("%d minute ago", "%d minutes ago", minutes);
			return formatElapsed("%d second ago", "%d seconds ago", seconds);
		}
	}   // namespace OldTime

	struct Translations
	{
		std::string phrases[5];
		std::string singular[5];
		std::string plural[5];
		int rule = 0;   // 0: one/other, 1: slavic-like

		bool isSingular(uint32_t count) const
		{
			if (rule == 1)
				return count % 10 == 1 && count % 100 != 11;
			return count == 1;
		}

		std::string elapsed(EsElapsedUnit unit, uint32_t count) const
		{
			const size_t index = static_cast<size_t>(unit);
			return isSingular(count) ? singular[index] : plural[index];
		}
	};

	Translations englishTranslations()
	{
		Translations tr;
		tr.phrases[0] = "never";
		tr.phrases[1] = "%d d";
		tr.phrases[2] = "%d h";
		tr.phrases[3] = "%d mn";
		tr.phrases[4] = "%d sec";
		const char* singular[] = { "%d year ago", "%d day ago", "%d hour ago", "%d minute ago", "%d second ago" };
		const char* plural[] = { "%d years ago", "%d days ago", "%d hours ago", "%d minutes ago", "%d seconds ago" };
		for (int i = 0; i < 5; ++i)
		{
			tr.singular[i] = singular[i];
			tr.plural[i] = plural[i];
		}
		return tr;
	}

	Translations translatedTranslations()
	{
		Translations tr;
		tr.phrases[0] = "jamais";
		tr.phrases[1] = "100%% %d jours";
		tr.phrases[2] = "%d heures";
		tr.phrases[3] = "%d minutes";
		tr.phrases[4] = "%d secondes";
		tr.singular[0] = "il y a %d an";
		tr.singular[1] = "il y a %d jour";
		tr.singular[2] = "il y a %d heure";
		tr.singular[3] = "il y a %d minute";
		tr.singular[4] = "il y a %d seconde";
		tr.plural[0] = "il y a %d ans";
		tr.plural[1] = "il y a %d jours";
		tr.plural[2] = "il y a %d heures";
		tr.plural[3] = "il y a %d minutes";
		tr.plural[4] = "il y a %d secondes";
		return tr;
	}

	Translations slavicTranslations()
	{
		Translations tr = translatedTranslations();
		tr.phrases[0] = "никогда";
		tr.phrases[1] = "%d д";
		tr.phrases[2] = "%d ч";
		tr.phrases[3] = "%d мин";
		tr.phrases[4] = "%d с";
		tr.singular[0] = "год %d назад";
		tr.plural[0] = "лет %d назад";
		tr.singular[1] = "день %d назад";
		tr.plural[1] = "дней %d назад";
		tr.singular[2] = "час %d назад";
		tr.plural[2] = "часов %d назад";
		tr.singular[3] = "минуту %d назад";
		tr.plural[3] = "минут %d назад";
		tr.singular[4] = "секунду %d назад";
		tr.plural[4] = "секунд %d назад";
		tr.rule = 1;
		return tr;
	}

	Translations longTranslations()
	{
		Translations tr = englishTranslations();
		tr.phrases[1] = std::string(253, 'x') + " %d";
		tr.singular[4] = std::string(253, 'y') + " %d";
		tr.plural[4] = std::string(253, 'z') + " %d";
		return tr;
	}

	void phraseCallback(void* context, EsTimePhrase phrase, void* out, EsAppend append)
	{
		const std::string& text = static_cast<const Translations*>(context)->phrases[static_cast<size_t>(phrase)];
		if (!text.empty())
			append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void elapsedCallback(void* context, EsElapsedUnit unit, uint32_t count, void* out, EsAppend append)
	{
		const std::string text = static_cast<const Translations*>(context)->elapsed(unit, count);
		if (!text.empty())
			append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	std::string ffiSeconds(const Translations& tr, long seconds, bool asTime)
	{
		EsTimeTextOps ops = { const_cast<Translations*>(&tr), phraseCallback, elapsedCallback };
		std::string out;
		es_time_seconds_to_string(seconds, asTime, &ops, &out, Utils::RustText::append);
		return out;
	}

	std::string ffiElapsed(const Translations& tr, int64_t now, int64_t time)
	{
		EsTimeTextOps ops = { const_cast<Translations*>(&tr), phraseCallback, elapsedCallback };
		std::string out;
		es_time_elapsed_since(now, time, &ops, &out, Utils::RustText::append);
		return out;
	}

	std::string oldSecondsWith(const Translations& tr, long seconds, bool asTime)
	{
		if (seconds == 0)
			return tr.phrases[0];
		if (asTime)
			return OldTime::clockText(seconds);

		const long d = seconds / 86400;
		long h = (seconds / 3600) % 24;
		const long m = (seconds / 60) % 60;
		const long s = seconds % 60;
		std::string text = d > 1 ? OldTime::formatCountTemplate(tr.phrases[1], d) : "";
		if (d <= 1)
			h += d * 24;
		if (h > 0)
			text += (text.empty() ? "" : " ") + OldTime::formatCountTemplate(tr.phrases[2], h);
		if (m > 0)
			text += (text.empty() ? "" : " ") + OldTime::formatCountTemplate(tr.phrases[3], m);
		return text.empty() ? OldTime::formatCountTemplate(tr.phrases[4], s) : text;
	}

	std::string oldElapsedWith(const Translations& tr, int64_t now, int64_t time)
	{
		if (time == 0 || time == -1)
			return tr.phrases[0];
		const int64_t current = now < 0 ? 0 : now;
		const uint32_t total = static_cast<uint32_t>(current - time);
		const uint32_t days = total / 86400;
		const uint32_t hours = (total / 3600) % 24;
		const uint32_t minutes = (total / 60) % 60;
		const uint32_t seconds = total % 60;
		EsElapsedUnit unit;
		uint32_t count;
		if (days > 365)
		{
			unit = EsElapsedUnit::Year;
			count = days / 365;
		}
		else if (days > 0)
		{
			unit = EsElapsedUnit::Day;
			count = days;
		}
		else if (hours > 0)
		{
			unit = EsElapsedUnit::Hour;
			count = hours;
		}
		else if (minutes > 0)
		{
			unit = EsElapsedUnit::Minute;
			count = minutes;
		}
		else
		{
			unit = EsElapsedUnit::Second;
			count = seconds;
		}
		return OldTime::formatCountTemplate(tr.elapsed(unit, count), count);
	}

	void testTimeFfi()
	{
		const std::vector<std::string> formats = { "", "%m/%d/%Y", "%d/%m/%Y", "%Y-%m-%d", "abc", "%" };
		for (int i = 0; i < 2000; ++i)
		{
			const std::string format = i < static_cast<int>(formats.size() * 4) ? formats[static_cast<size_t>(i) % formats.size()] : randomBytes(12, true);
			for (int include = 0; include < 2; ++include)
				for (int clock12 = 0; clock12 < 2; ++clock12)
				{
					std::string got;
					es_time_system_date_format(view(format), include != 0, clock12 != 0, &got, Utils::RustText::append);
					const std::string expected = OldTime::systemDateFormat(format, include != 0, clock12 != 0);
					check(got == expected, "system date format");
				}
		}

		const std::vector<Translations> providers = { englishTranslations(), translatedTranslations(), slavicTranslations(), longTranslations() };
		for (const Translations& tr : providers)
		{
			for (long seconds = -5000; seconds <= 200000; ++seconds)
			{
				const std::string text = std::to_string(seconds);
				check(ffiSeconds(tr, seconds, false) == oldSecondsWith(tr, seconds, false), "seconds text " + text);
				check(ffiSeconds(tr, seconds, true) == oldSecondsWith(tr, seconds, true), "seconds clock " + text);
			}
			for (int i = 0; i < 20000; ++i)
			{
				const int64_t value = static_cast<int64_t>(generator());
				const std::string text = std::to_string(value);
				check(ffiSeconds(tr, static_cast<long>(value), false) == oldSecondsWith(tr, static_cast<long>(value), false), "seconds random " + text);
				check(ffiSeconds(tr, static_cast<long>(value), true) == oldSecondsWith(tr, static_cast<long>(value), true), "clock random " + text);
			}
		}

		for (int i = 0; i < 100000; ++i)
		{
			const int64_t now = (i % 100 == 0 ? -static_cast<int64_t>(below(1000)) : static_cast<int64_t>(below(3000000000)));
			const int64_t time = i % 50 == 0 ? (yes() ? 0 : -1) : static_cast<int64_t>(below(4000000000)) - 500000000LL;
			for (const Translations& tr : providers)
				check(ffiElapsed(tr, now, time) == oldElapsedWith(tr, now, time), "elapsed random");
		}
	}

	void testTimeWrappers()
	{
		// The C++ wrapper against the old rules with the real gettext callbacks
		for (long seconds = -4000; seconds <= 20000; ++seconds)
		{
			const std::string text = std::to_string(seconds);
			check(Utils::Time::secondsToString(seconds, false) == OldTime::secondsToString(seconds, false), "secondsToString wrapper " + text);
			check(Utils::Time::secondsToString(seconds, true) == OldTime::secondsToString(seconds, true), "secondsToString clock wrapper " + text);
		}
		for (int i = 0; i < 5000; ++i)
		{
			const long seconds = static_cast<long>(static_cast<int64_t>(generator()));
			const std::string text = std::to_string(seconds);
			check(Utils::Time::secondsToString(seconds, false) == OldTime::secondsToString(seconds, false), "secondsToString random wrapper " + text);
			check(Utils::Time::secondsToString(seconds, true) == OldTime::secondsToString(seconds, true), "clock random wrapper " + text);
		}

		check(Utils::Time::getElapsedSinceString(0) == OldTime::elapsedSince(std::time(nullptr), 0), "elapsed never 0");
		check(Utils::Time::getElapsedSinceString(static_cast<time_t>(-1)) == OldTime::elapsedSince(std::time(nullptr), -1), "elapsed never -1");

		const time_t now = std::time(nullptr);
		const time_t offsets[] = { 3 * 3600 + 20 * 60 + 30, 2 * 86400 + 3 * 3600 + 20 * 60 + 30, 500 * 86400 + 3 * 3600 + 20 * 60 + 30,
			900 * 86400 + 3 * 3600 + 20 * 60 + 30 };
		for (time_t offset : offsets)
		{
			const time_t past = now - offset;
			const time_t before = std::time(nullptr);
			const std::string got = Utils::Time::getElapsedSinceString(past);
			const std::string expected = OldTime::elapsedSince(before, past);
			// A second could pass between both calls, but the offset keeps the same unit and count
			check(got == expected, "elapsed wrapper " + std::to_string(offset));
		}

		for (bool includeHours : { false, true })
		{
			const std::string expected = OldTime::systemDateFormatOld(includeHours);
			check(Utils::Time::getSystemDateFormat(includeHours) == expected, "system date format wrapper");
		}
	}

	// -------------------------------------------------------------------------------------------------
	// Old language choices of LocaleES.cpp and SystemLocale.cpp
	// -------------------------------------------------------------------------------------------------

	namespace OldLocale
	{
		bool isUntranslated(const std::string& locale)
		{
			return locale == "C" || locale == "POSIX" || locale.compare(0, 2, "C.") == 0;
		}

		std::string unixLanguage(const std::string& language, const std::string& lcAll, const std::string& lcMessages, const std::string& lang)
		{
			std::string value;
			for (const std::string* found : { &language, &lcAll, &lcMessages, &lang })
				if (value.empty() && !found->empty())
					value = *found;
			const size_t end = value.find_first_of(":.@");
			if (end != std::string::npos)
				value.resize(end);
			return value.empty() || isUntranslated(value) ? "en_US" : value;
		}

		std::string windowsLanguage(const std::string& language, const std::string& userLocale)
		{
			std::string value = language;
			if (value.empty())
			{
				value = userLocale;
				for (char& byte : value)
					if (byte == '-')
						byte = '_';
			}
			const size_t end = value.find(':');
			if (end != std::string::npos)
				value.resize(end);
			return value.empty() ? "en_US" : value;
		}

		std::string chosenLanguage(const std::string& setting, const std::string& system)
		{
			return setting.empty() ? system : setting;
		}

		bool isRtl(const std::string& language)
		{
			return language.find("ar") == 0 || language.find("he") == 0;
		}
	}   // namespace OldLocale

	std::string ffiUnixLanguage(const std::string& language, const std::string& lcAll, const std::string& lcMessages, const std::string& lang)
	{
		std::string out;
		es_locale_unix_language(view(language), view(lcAll), view(lcMessages), view(lang), &out, Utils::RustText::append);
		return out;
	}

	std::string ffiWindowsLanguage(const std::string& language, const std::string& userLocale)
	{
		std::string out;
		es_locale_windows_language(view(language), view(userLocale), &out, Utils::RustText::append);
		return out;
	}

	std::string ffiChosenLanguage(const std::string& setting, const std::string& system)
	{
		std::string out;
		es_locale_choose_language(view(setting), view(system), &out, Utils::RustText::append);
		return out;
	}

	void testLocaleFfi()
	{
		const std::vector<std::string> unixValues = { "", "C", "POSIX", "C.UTF-8", "fr_FR", "fr_FR.UTF-8", "de_DE@euro", "en_US:en", "pt_BR:UTF-8",
			"fr-FR", "x", ":", "a@b", "ä_Ö", "C:" };
		for (const std::string& a : unixValues)
			for (const std::string& b : unixValues)
				for (const std::string& c : unixValues)
					for (const std::string& d : unixValues)
						check(ffiUnixLanguage(a, b, c, d) == OldLocale::unixLanguage(a, b, c, d), "unix language table");

		for (int i = 0; i < 100000; ++i)
		{
			const std::string a = randomBytes(10, false);
			const std::string b = randomBytes(10, false);
			const std::string c = randomBytes(10, false);
			const std::string d = randomBytes(10, false);
			check(ffiUnixLanguage(a, b, c, d) == OldLocale::unixLanguage(a, b, c, d), "unix language random");

			const std::string language = randomBytes(10, false);
			const std::string user = randomBytes(12, false);
			check(ffiWindowsLanguage(language, user) == OldLocale::windowsLanguage(language, user), "windows language random");

			const std::string setting = randomBytes(8, false);
			const std::string system = randomBytes(8, false);
			check(ffiChosenLanguage(setting, system) == OldLocale::chosenLanguage(setting, system), "chosen language random");

			const std::string locale = randomBytes(10, false);
			check(es_locale_is_untranslated(view(locale)) == OldLocale::isUntranslated(locale), "untranslated random");
			check(es_locale_is_rtl(view(locale)) == OldLocale::isRtl(locale), "rtl random");
		}

		const std::string rtlValues[] = { "", "ar", "ar_SA", "ar-EG", "he", "he_IL", "he-IL", "AR", "He", "fr_FR", "xar", "a", "h" };
		for (const std::string& value : rtlValues)
			check(es_locale_is_rtl(view(value)) == OldLocale::isRtl(value), "rtl table " + value);

		for (const std::string& value : unixValues)
			check(es_locale_is_untranslated(view(value)) == OldLocale::isUntranslated(value), "untranslated table " + value);
	}

	struct SavedEnv
	{
		bool isSet;
		std::string value;
	};

	SavedEnv getEnv(const char* name)
	{
		const char* value = std::getenv(name);
		return { value != nullptr, value != nullptr ? value : "" };
	}

	void restoreEnv(const char* name, const SavedEnv& saved)
	{
		if (saved.isSet)
			setenv(name, saved.value.c_str(), 1);
		else
			unsetenv(name);
	}

	void testSystemLocaleWrapper()
	{
		const char* names[] = { "LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG" };
		const std::vector<SavedEnv> saved = { getEnv(names[0]), getEnv(names[1]), getEnv(names[2]), getEnv(names[3]) };
		const std::vector<std::vector<std::optional<std::string>>> cases = {
			{ std::nullopt, std::nullopt, std::nullopt, std::nullopt },
			{ "", std::nullopt, std::nullopt, std::nullopt },
			{ "fr_FR", "", "", "de_DE" },
			{ "", "de_DE.UTF-8@euro", "it_IT", "pt_BR" },
			{ "", "", "es_ES:en", "fr_FR" },
			{ "", "", "", "ja_JP.UTF-8" },
			{ "C.UTF-8", "fr_FR", "de_DE", "it_IT" },
			{ "POSIX", "fr_FR", "de_DE", "it_IT" },
			{ ":fr_FR", "de_DE", "it_IT", "pt_BR" },
			{ "xx@euro", "fr_FR", "de_DE", "it_IT" },
			{ "", "", "", "fr-FR" },
		};

		for (const auto& env : cases)
		{
			std::string values[4];
			for (int i = 0; i < 4; ++i)
			{
				if (env[i])
				{
					setenv(names[i], env[i]->c_str(), 1);
					values[i] = *env[i];
				}
				else
				{
					unsetenv(names[i]);
					values[i] = "";
				}
			}
			const std::string expected = OldLocale::unixLanguage(values[0], values[1], values[2], values[3]);
			check(SystemLocale::language() == expected, "SystemLocale::language " + expected);
		}

		for (int i = 0; i < 4; ++i)
			restoreEnv(names[i], saved[i]);
	}
}   // namespace

int main()
{
	testMath();
	testTimeFfi();
	testTimeWrappers();
	testLocaleFfi();
	testSystemLocaleWrapper();

	if (failures == 0)
		std::puts("all tests passed");
	else
		std::fprintf(stderr, "%d failures\n", failures);
	return failures == 0 ? 0 : 1;
}
