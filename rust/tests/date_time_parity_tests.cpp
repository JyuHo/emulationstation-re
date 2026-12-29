// Compares the date and time components, now in Rust, with the C++ code they replaced
// (reference/OldDateTime.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldDateTime.h"

#include "es_rust_date_time.h"
#include "utils/RustText.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	int64_t between(int64_t low, int64_t high)
	{
		const uint64_t span = static_cast<uint64_t>(high - low + 1);
		const uint64_t value = (static_cast<uint64_t>(generator()) << 32) | generator();
		return low + static_cast<int64_t>(value % span);
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what.c_str());
	}

	bool isNear(float a, float b)
	{
		return std::abs(a - b) < 0.001f || a == b;
	}

	std::string gSystemFormat = "%m/%d/%Y";
	std::string gUnknown = "Unknown";
	int64_t gNow = 1'700'000'000;

	OldDateTime::Size simulatedMeasure(const std::string& text)
	{
		float width = 0.0f;
		for (unsigned char c : text)
			width += 4.0f + static_cast<float>((c * 7) % 11);
		const float height = text.empty() ? 0.0f : 12.0f + static_cast<float>(text.size() % 5) * 2.0f;
		return { width, height };
	}

	OldDateTime::Size simulatedMetrics(const std::string& text)
	{
		const OldDateTime::Size size = simulatedMeasure(text);
		return { size.width + 1.0f, size.height + 3.0f };
	}

	std::string counted(unsigned int count, const char* singular, const char* plural)
	{
		return std::to_string(count) + " " + (count == 1 ? singular : plural);
	}

	std::string simulatedElapsed(int64_t time)
	{
		if (time == 0 || time == -1)
			return "never";
		const uint32_t total = static_cast<uint32_t>(gNow - time);
		const uint32_t days = total / 86400;
		const uint32_t hours = total / 3600 % 24;
		const uint32_t minutes = total / 60 % 60;
		const uint32_t seconds = total % 60;
		if (days > 365)
			return counted(days / 365, "year ago", "years ago");
		if (days > 0)
			return counted(days, "day ago", "days ago");
		if (hours > 0)
			return counted(hours, "hour ago", "hours ago");
		if (minutes > 0)
			return counted(minutes, "minute ago", "minutes ago");
		return counted(seconds, "second ago", "seconds ago");
	}

	OldDateTime::Host makeHost()
	{
		OldDateTime::Host host;
		host.now = []
		{ return gNow; };
		host.systemDateFormat = []
		{ return gSystemFormat; };
		host.elapsed = [](int64_t time)
		{ return simulatedElapsed(time); };
		host.unknown = []
		{ return gUnknown; };
		host.metrics = [](const std::string& text)
		{ return simulatedMetrics(text); };
		host.measure = [](const std::string& text)
		{ return simulatedMeasure(text); };
		return host;
	}

	void appendText(void* out, EsAppend append, const std::string& text)
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	extern "C" int64_t callbackNow(void*)
	{
		return gNow;
	}

	extern "C" int64_t callbackToTime(void*, EsDateTimeFields date)
	{
		tm fields{};
		fields.tm_year = date.year;
		fields.tm_mon = date.month;
		fields.tm_mday = date.day;
		fields.tm_hour = date.hour;
		fields.tm_min = date.minute;
		fields.tm_sec = date.second;
		fields.tm_isdst = date.isDst;
		return static_cast<int64_t>(mktime(&fields));
	}

	extern "C" void callbackFromTime(void*, int64_t value, EsDateTimeFields* out)
	{
		const time_t time = static_cast<time_t>(value);
		tm fields{};
		if (const tm* local = localtime(&time))
			fields = *local;
		else
		{
			fields.tm_mday = 1;
			fields.tm_isdst = -1;
		}
		*out = { fields.tm_year, fields.tm_mon, fields.tm_mday, fields.tm_hour, fields.tm_min, fields.tm_sec, fields.tm_isdst };
	}

	extern "C" void callbackSystemFormat(void*, void* out, EsAppend append)
	{
		appendText(out, append, gSystemFormat);
	}

	extern "C" void callbackElapsed(void*, int64_t time, void* out, EsAppend append)
	{
		appendText(out, append, simulatedElapsed(time));
	}

	extern "C" void callbackUnknown(void*, void* out, EsAppend append)
	{
		appendText(out, append, gUnknown);
	}

	extern "C" EsDateTimeSize callbackMeasure(void*, EsText text)
	{
		const OldDateTime::Size size = simulatedMeasure(Utils::RustText::text(text));
		return { size.width, size.height };
	}

	const EsDateTimeOps CALLBACKS = { nullptr, callbackNow, callbackToTime, callbackFromTime, callbackSystemFormat, callbackElapsed, callbackUnknown, callbackMeasure };

	const char* const FORMATS[] = {
		"%Y%m%dT%H%M%S", "%Y-%m-%d", "%d/%m/%Y", "%m/%d/%Y", "%m/%d/%Y %I:%M %p", "%H:%M:%S", "%d.%m.%y", "%Y", "%S:%M:%H",
		"%d/%m/%Y %H:%M:%S", "", "%", "%%", "%q", "a%qb%", "é %Y", "%d/%m/%Y %"
	};

	std::string formatValue()
	{
		static const std::string WITH_NUL = []()
		{
			std::string value = "%Y";
			value.push_back('\0');
			value += "%d";
			return value;
		}();
		if (below(8) == 0)
			return WITH_NUL;
		return FORMATS[below(static_cast<int>(std::size(FORMATS)))];
	}

	const char* const SYSTEM_FORMATS[] = {
		"%m/%d/%Y", "%d/%m/%Y", "%Y-%m-%d", "%d.%m.%y", "%m/%d/%y", "%Y%m%d", "%d-%m-%Y", "%m-%d-%Y", "%Y/%m/%d", "%d %m %Y",
		"%Y", "%m", "%d", "%d/%m/%Y%", "", "%m/%m/%d", "%d.%d.%Y", "é %d/%m/%Y"
	};

	std::string systemFormat()
	{
		static const std::string WITH_NUL = []()
		{
			std::string value = "%d/%m/%Y";
			value.push_back('\0');
			value += "x";
			return value;
		}();
		if (below(12) == 0)
			return WITH_NUL;
		return SYSTEM_FORMATS[below(static_cast<int>(std::size(SYSTEM_FORMATS)))];
	}

	const char* const UNKNOWNS[] = { "Unknown", "Inconnu", "?", "", "é" };

	const std::string VALUES[] = {
		"", "not-a-date-time", "00000000T000000", "19700101T000000", "19700102T000000", "19941121T183005", "1994", "1994-11",
		"20240229T123456", "20230229T000000", "19941399T256199", "1800", "0024", "9999", "abcd", "20240331T023000",
		"20241027T023000", "20230326T023000", "20231029T023000"
	};

	std::string randomValue()
	{
		static const std::string WITH_NUL = []()
		{
			std::string value = "1994";
			value.push_back('\0');
			value += "1101T000000";
			return value;
		}();
		if (below(24) == 0)
			return WITH_NUL;

		switch (below(4))
		{
		case 0:
			return VALUES[below(static_cast<int>(std::size(VALUES)))];
		case 1:
		{
			const int64_t time = between(0, 4'102'444'800LL);
			return OldDateTime::formatTime(static_cast<time_t>(time), "%Y%m%dT%H%M%S");
		}
		case 2:
		{
			std::string value = VALUES[below(static_cast<int>(std::size(VALUES)))];
			const int length = static_cast<int>(value.size());
			if (below(2) == 0 && length > 0)
				value.resize(static_cast<size_t>(below(length + 1)));
			else if (length > 0)
				value[static_cast<size_t>(below(length))] = "0123456789T:-/ APM\xc3\xa9\xff"[below(21)];
			return value;
		}
		default:
		{
			static const char ALPHABET[] = "0123456789T:-/ APM\xc3\xa9\xff";
			std::string value;
			const int length = below(22);
			for (int i = 0; i < length; ++i)
				value += ALPHABET[below(static_cast<int>(sizeof(ALPHABET)) - 1)];
			return value;
		}
		}
	}

	struct NewDateTime
	{
		EsDateTimeComponent* state = es_date_time_component_new(&CALLBACKS);

		~NewDateTime()
		{
			es_date_time_component_free(state);
		}

		std::string value() const
		{
			std::string out;
			es_date_time_component_value(state, &out, Utils::RustText::append);
			return out;
		}

		std::string text() const
		{
			std::string out;
			es_date_time_component_text(state, &CALLBACKS, &out, Utils::RustText::append);
			return out;
		}
	};

	void compareDateTime(const OldDateTime::DateTimeComponent& old, const NewDateTime& now, const std::string& what)
	{
		check(old.getValue() == now.value(), "date time value " + what);
		check(old.getDisplayString() == now.text(), "date time text " + what);
	}

	struct NewDateTimeEdit
	{
		EsDateTimeEditComponent* state = es_date_time_edit_new();
		float size[2] = { 0.0f, 0.0f };
		std::string display;

		~NewDateTimeEdit()
		{
			es_date_time_edit_free(state);
		}

		std::string value() const
		{
			std::string out;
			es_date_time_edit_value(state, &out, Utils::RustText::append);
			return out;
		}

		// What DateTimeEditComponent::updateTextCache does: display, build the text cache, give its metrics.
		std::string updateText()
		{
			display.clear();
			es_date_time_edit_display(state, &CALLBACKS, &display, Utils::RustText::append);
			const OldDateTime::Size metrics = simulatedMetrics(display);
			EsDateTimeEditText built = {};
			es_date_time_edit_text_built(state, Utils::RustText::view(display), metrics.width, metrics.height, &CALLBACKS, &built);
			if (built.resized)
			{
				size[0] = built.width;
				size[1] = built.height;
			}
			return display;
		}
	};

	void compareDateTimeEdit(const OldDateTime::DateTimeEditComponent& old, const NewDateTimeEdit& now, const std::string& what)
	{
		check(old.getValue() == now.value(), "date edit value " + what);
		check(old.mDisplay == now.display, "date edit text " + what);
		check(isNear(old.mSize[0], now.size[0]) && isNear(old.mSize[1], now.size[1]), "date edit size " + what);

		float oldBox[4] = {};
		float newBox[4] = {};
		const bool hasOld = old.selectedBox(oldBox);
		const bool hasNew = es_date_time_edit_box(now.state, newBox);
		check(hasOld == hasNew, "date edit box " + what);
		if (hasOld && hasNew)
			for (int i = 0; i < 4; ++i)
				check(isNear(oldBox[i], newBox[i]), "date edit box place " + what);
	}

	void testDateTimeLimits()
	{
		OldDateTime::DateTimeComponent old(makeHost());
		NewDateTime now;
		compareDateTime(old, now, "initial");

		old.setFormat("");
		es_date_time_component_set_format(now.state, Utils::RustText::view(""));
		compareDateTime(old, now, "empty format");
		old.setDisplayRelative(true);
		es_date_time_component_set_display_relative(now.state, true);
		compareDateTime(old, now, "relative unset");
		old.setValue("19941121T183005");
		es_date_time_component_set_value(now.state, Utils::RustText::view("19941121T183005"), &CALLBACKS);
		compareDateTime(old, now, "relative value");
		old.setDisplayRelative(false);
		es_date_time_component_set_display_relative(now.state, false);
		compareDateTime(old, now, "formatted value");
		old.setFormat("%Y-%m-%d %H:%M:%S");
		es_date_time_component_set_format(now.state, Utils::RustText::view("%Y-%m-%d %H:%M:%S"));
		compareDateTime(old, now, "formatted with time");
	}

	void testDateTimeRandom(int cases)
	{
		for (int i = 0; i < cases; ++i)
		{
			gSystemFormat = systemFormat();
			gUnknown = UNKNOWNS[below(static_cast<int>(std::size(UNKNOWNS)))];
			gNow = below(4) == 0 ? between(0, 4'102'444'800LL) : 1'700'000'000LL + between(-1'000'000, 1'000'000);

			OldDateTime::DateTimeComponent old(makeHost());
			NewDateTime now;
			compareDateTime(old, now, "new");

			for (int step = 0, steps = 1 + below(10); step < steps; ++step)
			{
				switch (below(5))
				{
				case 0:
				case 1:
				{
					const std::string value = randomValue();
					old.setValue(value);
					es_date_time_component_set_value(now.state, Utils::RustText::view(value), &CALLBACKS);
					break;
				}
				case 2:
				case 3:
				{
					const std::string format = formatValue();
					old.setFormat(format);
					es_date_time_component_set_format(now.state, Utils::RustText::view(format));
					break;
				}
				default:
				{
					const bool relative = yes();
					old.setDisplayRelative(relative);
					es_date_time_component_set_display_relative(now.state, relative);
					break;
				}
				}
				compareDateTime(old, now, "step");
			}
		}
	}

	void testEditLimits()
	{
		// A date at the end of a month, with fields in an order given by the system format.
		gSystemFormat = "%m/%d/%Y";
		gNow = 1'700'000'000;
		{
			OldDateTime::DateTimeEditComponent old(makeHost(), 0);
			NewDateTimeEdit now;
			es_date_time_edit_set_display_mode(now.state, ES_DATE_TIME_DATE, &CALLBACKS);
			now.updateText();
			now.updateText();
			compareDateTimeEdit(old, now, "constructor");

			old.setValue("20240131T101112");
			es_date_time_edit_set_value(now.state, Utils::RustText::view("20240131T101112"), &CALLBACKS);
			now.updateText();
			compareDateTimeEdit(old, now, "set value");

			const OldDateTime::InputResult oldOk = old.input(OldDateTime::Action::Ok);
			EsDateTimeEditInput newOk = {};
			es_date_time_edit_input(now.state, ES_DATE_TIME_ACTION_OK, &CALLBACKS, &newOk);
			check(oldOk.handled == newOk.handled && oldOk.updateText == newOk.updateText, "edit OK");
			if (newOk.updateText)
				now.updateText();
			compareDateTimeEdit(old, now, "editing");

			const OldDateTime::InputResult oldUp = old.input(OldDateTime::Action::Up);
			EsDateTimeEditInput newUp = {};
			es_date_time_edit_input(now.state, ES_DATE_TIME_ACTION_UP, &CALLBACKS, &newUp);
			check(oldUp.handled == newUp.handled && oldUp.updateText == newUp.updateText, "edit up");
			if (newUp.updateText)
				now.updateText();
			compareDateTimeEdit(old, now, "month plus one");

			old.setValue("20240201T000000");
			es_date_time_edit_set_value(now.state, Utils::RustText::view("20240201T000000"), &CALLBACKS);
			now.updateText();
			const OldDateTime::InputResult oldRight = old.input(OldDateTime::Action::Right);
			EsDateTimeEditInput newRight = {};
			es_date_time_edit_input(now.state, ES_DATE_TIME_ACTION_RIGHT, &CALLBACKS, &newRight);
			check(oldRight.handled == newRight.handled && oldRight.updateText == newRight.updateText, "edit right");
			if (newRight.updateText)
				now.updateText();
			const OldDateTime::InputResult oldDown = old.input(OldDateTime::Action::Down);
			EsDateTimeEditInput newDown = {};
			es_date_time_edit_input(now.state, ES_DATE_TIME_ACTION_DOWN, &CALLBACKS, &newDown);
			check(oldDown.handled == newDown.handled && oldDown.updateText == newDown.updateText, "edit down");
			if (newDown.updateText)
				now.updateText();
			compareDateTimeEdit(old, now, "day wraps");

			const OldDateTime::InputResult oldBack = old.input(OldDateTime::Action::Back);
			EsDateTimeEditInput newBack = {};
			es_date_time_edit_input(now.state, ES_DATE_TIME_ACTION_BACK, &CALLBACKS, &newBack);
			check(oldBack.handled == newBack.handled && oldBack.updateText == newBack.updateText, "edit back");
			if (newBack.updateText)
				now.updateText();
			compareDateTimeEdit(old, now, "restored");
		}

		// Relative mode is read-only and refreshes after more than one second.
		{
			OldDateTime::DateTimeEditComponent old(makeHost(), 2);
			NewDateTimeEdit now;
			es_date_time_edit_set_display_mode(now.state, ES_DATE_TIME_RELATIVE_TO_NOW, &CALLBACKS);
			now.updateText();
			now.updateText();
			compareDateTimeEdit(old, now, "relative constructor");

			old.setValue("20240131T101112");
			es_date_time_edit_set_value(now.state, Utils::RustText::view("20240131T101112"), &CALLBACKS);
			now.updateText();
			const OldDateTime::InputResult oldOk = old.input(OldDateTime::Action::Ok);
			EsDateTimeEditInput newOk = {};
			es_date_time_edit_input(now.state, ES_DATE_TIME_ACTION_OK, &CALLBACKS, &newOk);
			check(oldOk.handled == newOk.handled && oldOk.updateText == newOk.updateText, "relative OK");
			compareDateTimeEdit(old, now, "relative read only");

			for (int delta : { 0, 1000, 1, 500, 501, -100, 1001 })
			{
				gNow += 10;
				old.update(delta);
				const bool changed = es_date_time_edit_update(now.state, delta);
				if (changed)
					now.updateText();
				compareDateTimeEdit(old, now, "relative timer");
			}
		}

		// Uppercase and auto-sizing on/off.
		{
			gSystemFormat = "%d %b %Y";
			gUnknown = "Unknown";
			gNow = 1'700'000'000;
			OldDateTime::DateTimeEditComponent old(makeHost(), 0);
			NewDateTimeEdit now;
			es_date_time_edit_set_display_mode(now.state, ES_DATE_TIME_DATE, &CALLBACKS);
			now.updateText();
			now.updateText();
			old.setValue("20240131T000000");
			es_date_time_edit_set_value(now.state, Utils::RustText::view("20240131T000000"), &CALLBACKS);
			now.updateText();
			old.setUppercase(true);
			es_date_time_edit_set_uppercase(now.state, true);
			now.updateText();
			compareDateTimeEdit(old, now, "uppercase");

			old.setAutoSize(false);
			es_date_time_edit_set_auto_size(now.state, false);
			old.setValue("20240202T000000");
			es_date_time_edit_set_value(now.state, Utils::RustText::view("20240202T000000"), &CALLBACKS);
			now.updateText();
			compareDateTimeEdit(old, now, "fixed size");

			old.onSizeChanged();
			es_date_time_edit_set_auto_size(now.state, false);
			now.updateText();
			compareDateTimeEdit(old, now, "on size changed");
		}

		// An unset value starts editing from now.
		{
			gNow = 1'700'000'000;
			gSystemFormat = "%m/%d/%Y";
			OldDateTime::DateTimeEditComponent old(makeHost(), 0);
			NewDateTimeEdit now;
			es_date_time_edit_set_display_mode(now.state, ES_DATE_TIME_DATE, &CALLBACKS);
			now.updateText();
			now.updateText();
			const OldDateTime::InputResult oldOk = old.input(OldDateTime::Action::Ok);
			EsDateTimeEditInput newOk = {};
			es_date_time_edit_input(now.state, ES_DATE_TIME_ACTION_OK, &CALLBACKS, &newOk);
			check(oldOk.handled == newOk.handled && oldOk.updateText == newOk.updateText, "unset OK");
			if (newOk.updateText)
				now.updateText();
			compareDateTimeEdit(old, now, "unset starts now");
		}

		// Every system format and display mode.
		static const int MODES[] = { 0, 1, 2 };
		for (const char* format : SYSTEM_FORMATS)
		{
			gSystemFormat = format;
			for (int mode : MODES)
			{
				gUnknown = UNKNOWNS[below(static_cast<int>(std::size(UNKNOWNS)))];
				OldDateTime::DateTimeEditComponent old(makeHost(), mode);
				NewDateTimeEdit now;
				es_date_time_edit_set_display_mode(now.state, static_cast<EsDateTimeDisplayMode>(mode), &CALLBACKS);
				now.updateText();
				now.updateText();
				old.setValue("20240229T123456");
				es_date_time_edit_set_value(now.state, Utils::RustText::view("20240229T123456"), &CALLBACKS);
				now.updateText();
				compareDateTimeEdit(old, now, std::string("format ") + format + " mode " + std::to_string(mode));
			}
		}
	}

	void testEditRandom(int cases)
	{
		static const OldDateTime::Action ACTIONS[] = { OldDateTime::Action::Ok, OldDateTime::Action::Back, OldDateTime::Action::Up,
			OldDateTime::Action::Down, OldDateTime::Action::Left, OldDateTime::Action::Right };
		static const EsDateTimeAction FFI_ACTIONS[] = { ES_DATE_TIME_ACTION_OK, ES_DATE_TIME_ACTION_BACK, ES_DATE_TIME_ACTION_UP,
			ES_DATE_TIME_ACTION_DOWN, ES_DATE_TIME_ACTION_LEFT, ES_DATE_TIME_ACTION_RIGHT };

		for (int i = 0; i < cases; ++i)
		{
			gSystemFormat = systemFormat();
			gUnknown = UNKNOWNS[below(static_cast<int>(std::size(UNKNOWNS)))];
			gNow = 1'700'000'000LL + between(-1'000'000, 1'000'000);
			const int mode = below(3);
			const EsDateTimeDisplayMode ffiMode = static_cast<EsDateTimeDisplayMode>(mode);

			OldDateTime::DateTimeEditComponent old(makeHost(), mode);
			NewDateTimeEdit now;
			es_date_time_edit_set_display_mode(now.state, ffiMode, &CALLBACKS);
			now.updateText();
			now.updateText();
			compareDateTimeEdit(old, now, "new");

			for (int step = 0, steps = 1 + below(14); step < steps; ++step)
			{
				switch (below(9))
				{
				case 0:
				{
					const int nextMode = below(3);
					old.setDisplayMode(nextMode);
					es_date_time_edit_set_display_mode(now.state, static_cast<EsDateTimeDisplayMode>(nextMode), &CALLBACKS);
					now.updateText();
					break;
				}
				case 1:
				case 2:
				{
					const std::string value = randomValue();
					old.setValue(value);
					es_date_time_edit_set_value(now.state, Utils::RustText::view(value), &CALLBACKS);
					now.updateText();
					break;
				}
				case 3:
				{
					const bool uppercase = yes();
					old.setUppercase(uppercase);
					es_date_time_edit_set_uppercase(now.state, uppercase);
					now.updateText();
					break;
				}
				case 4:
				{
					const bool autoSize = yes();
					old.setAutoSize(autoSize);
					es_date_time_edit_set_auto_size(now.state, autoSize);
					break;
				}
				case 5:
				{
					old.onSizeChanged();
					es_date_time_edit_set_auto_size(now.state, false);
					now.updateText();
					break;
				}
				case 6:
				{
					const int delta = below(3000) - 200;
					gNow += below(50);
					old.update(delta);
					if (es_date_time_edit_update(now.state, delta))
						now.updateText();
					break;
				}
				default:
				{
					const int action = below(6);
					const OldDateTime::InputResult oldResult = old.input(ACTIONS[action]);
					EsDateTimeEditInput newResult = {};
					es_date_time_edit_input(now.state, FFI_ACTIONS[action], &CALLBACKS, &newResult);
					check(oldResult.handled == newResult.handled, "edit input handled");
					check(oldResult.updateText == newResult.updateText, "edit input update");
					if (newResult.updateText)
						now.updateText();
					break;
				}
				}
				compareDateTimeEdit(old, now, "step");
			}
		}
	}
}   // namespace

int main()
{
	// with and without summer time, on both sides of Greenwich and of the equator
	for (const char* zone : { "UTC0", "CET-1CEST,M3.5.0,M10.5.0/3", "EST5EDT,M3.2.0,M11.1.0", "<+1030>-10:30<+11>-11,M10.1.0,M4.1.0" })
	{
		setenv("TZ", zone, 1);
		tzset();
		testDateTimeLimits();
		testEditLimits();
		testDateTimeRandom(1500);
		testEditRandom(1200);
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
