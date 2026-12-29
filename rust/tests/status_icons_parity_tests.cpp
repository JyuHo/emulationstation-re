// Compares the logic of the battery and network icons of the status bar, now in Rust, with the C++ code it replaced
// (reference/OldStatusIcons.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldStatusIcons.h"

#include "es_rust_status_icons.h"
#include "utils/RustText.h"

#include <cstdio>
#include <iterator>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what.c_str());
	}

	OldStatusIcons::BatteryInfo randomBattery()
	{
		OldStatusIcons::BatteryInfo info;
		info.hasBattery = below(5) != 0;
		info.level = below(10) == 0 ? -1 - below(4) : below(130);
		info.isCharging = yes();
		return info;
	}

	EsBatteryInfo toFfi(const OldStatusIcons::BatteryInfo& info)
	{
		return { info.hasBattery, info.level, info.isCharging };
	}

	const char* const PATHS[] = { ":battery/charge.svg", ":battery/full.svg", ":battery/75.svg", ":battery/50.svg", ":battery/25.svg", ":battery/empty.svg", "" };

	EsBatteryInfo gQuery = {};
	int gQueryCount = 0;

	EsBatteryInfo queryBattery()
	{
		++gQueryCount;
		return gQuery;
	}

	const char* const SHOW_BATTERY[] = { "", "icon", "text", "Text", "true", "false" };

	void testBatteryIcon()
	{
		OldStatusIcons::BatteryIcon old;
		EsBatteryIcon* now = es_battery_icon_new();
		const OldStatusIcons::BatteryInfo initial = randomBattery();
		old.setBattery(initial);
		es_battery_icon_set_battery(now, toFfi(initial));

		for (int step = 0; step < 1500; ++step)
		{
			const int action = below(10);
			if (action < 3)
			{
				const OldStatusIcons::BatteryInfo info = randomBattery();
				old.setBattery(info);
				es_battery_icon_set_battery(now, toFfi(info));
			}
			else if (action < 5)
			{
				const int which = below(6);
				const std::string path = PATHS[below(static_cast<int>(std::size(PATHS)))];
				old.setPath(which, path);
				es_battery_icon_set_path(now, static_cast<uint8_t>(which), Utils::RustText::view(path));
			}
			else
			{
				const std::string show = SHOW_BATTERY[below(static_cast<int>(std::size(SHOW_BATTERY)))];
				const OldStatusIcons::BatteryInfo answer = randomBattery();
				int oldCalls = 0;
				const auto oldResult = old.update(show, [&]()
				    {
					++oldCalls;
					return answer; });

				gQuery = toFfi(answer);
				gQueryCount = 0;
				EsBatteryIconUpdate update = {};
				std::string picture;
				es_battery_icon_update(now, Utils::RustText::view(show), queryBattery, &update, &picture, Utils::RustText::append);

				check(oldCalls == gQueryCount, "battery icon query calls");
				check(oldResult.updated == update.updated, "battery icon updated");
				check(oldResult.visible == update.visible, "battery icon visible");
				check(oldResult.setsPicture == update.setsPicture, "battery icon sets picture");
				if (oldResult.setsPicture)
					check(oldResult.picture == picture, "battery icon picture");
			}
		}

		es_battery_icon_free(now);
	}

	void testBatteryText()
	{
		OldStatusIcons::BatteryText old;
		EsBatteryText* now = es_battery_text_new();
		const OldStatusIcons::BatteryInfo initial = randomBattery();
		old.setBattery(initial);
		es_battery_text_set_battery(now, toFfi(initial));

		for (int step = 0; step < 1500; ++step)
		{
			if (below(3) == 0)
			{
				const OldStatusIcons::BatteryInfo info = randomBattery();
				old.setBattery(info);
				es_battery_text_set_battery(now, toFfi(info));
			}
			else
			{
				const std::string show = SHOW_BATTERY[below(static_cast<int>(std::size(SHOW_BATTERY)))];
				const OldStatusIcons::BatteryInfo answer = randomBattery();
				int oldCalls = 0;
				const auto oldResult = old.update(show, [&]()
				    {
					++oldCalls;
					return answer; });

				gQuery = toFfi(answer);
				gQueryCount = 0;
				EsBatteryTextUpdate update = {};
				std::string text;
				es_battery_text_update(now, Utils::RustText::view(show), queryBattery, &update, &text, Utils::RustText::append);

				check(oldCalls == gQueryCount, "battery text query calls");
				check(oldResult.updated == update.updated, "battery text updated");
				check(oldResult.visible == update.visible, "battery text visible");
				if (oldResult.updated)
					check(oldResult.text == text, "battery text value");
			}
		}
		es_battery_text_free(now);
	}

	void testNetworkIcon()
	{
		OldStatusIcons::NetworkIcon old;
		EsNetworkIcon* now = es_network_icon_new();

		for (int step = 0; step < 1500; ++step)
		{
			const int action = below(8);
			if (action < 3)
			{
				const bool connected = yes();
				const bool plane = yes();
				old.setState(connected, plane);
				es_network_icon_set_state(now, connected, plane);
			}
			else if (action < 5)
			{
				const std::string path = PATHS[below(static_cast<int>(std::size(PATHS)))];
				if (yes())
				{
					old.networkIcon = path;
					es_network_icon_set_network_path(now, Utils::RustText::view(path));
				}
				else
				{
					old.planemodeIcon = path;
					es_network_icon_set_planemode_path(now, Utils::RustText::view(path));
				}
			}
			else
			{
				const bool show = yes();
				const auto oldResult = old.update(show);
				EsNetworkIconUpdate update = {};
				std::string picture;
				es_network_icon_update(now, show, &update, &picture, Utils::RustText::append);

				check(oldResult.updated == update.updated, "network icon updated");
				check(oldResult.visible == update.visible, "network icon visible");
				check(oldResult.setsPicture == update.visible, "network icon sets picture");
				if (oldResult.setsPicture)
					check(oldResult.picture == picture, "network icon picture");
			}
		}
		es_network_icon_free(now);
	}
}   // namespace

int main()
{
	testBatteryIcon();
	testBatteryText();
	testNetworkIcon();
	if (failures != 0)
	{
		printf("%d failures\n", failures);
		return 1;
	}
	printf("status icons parity: OK\n");
	return 0;
}
