// Compares the decisions split from WindowInput.cpp, WindowRender.cpp, WindowSplash.cpp and WindowUpdate.cpp
// with the C++ code they replaced. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "es_rust_main_window.h"
#include "es_rust_window_dispatch.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	int failures = 0;
	std::mt19937 generator(20261231);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	template <typename T, size_t N>
	const T& one(const T (&items)[N])
	{
		return items[below(N)];
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 15)
			printf("FAILED %s\n", what.c_str());
	}

	struct OldRest
	{
		uint32_t idle = 0;
		int32_t clock = 0;
		bool sleeping = false;
		bool nextShort = false;

		bool wakes()
		{
			idle = 0;
			const bool wasSleeping = sleeping;
			sleeping = false;
			return wasSleeping;
		}

		bool isLong(uint32_t limit) const
		{
			return limit != 0 && idle >= limit;
		}

		bool fallsAsleep(uint32_t limit, bool allowed)
		{
			const bool falls = allowed && !sleeping && isLong(limit);
			sleeping = sleeping || falls;
			return falls;
		}

		bool clockIsLate(int32_t time)
		{
			const uint32_t resultBits = static_cast<uint32_t>(clock) - static_cast<uint32_t>(time);
			int32_t result;
			std::memcpy(&result, &resultBits, sizeof(result));
			const bool late = result <= 0;
			clock = late ? 1000 : result;
			return late;
		}
	};

	EsRest rustRest(const OldRest& old)
	{
		return { old.idle, old.clock, old.sleeping, old.nextShort };
	}

	OldRest oldRest(const EsRest& now)
	{
		OldRest old;
		old.idle = now.idle;
		old.clock = now.clock;
		old.sleeping = now.isSleeping;
		old.nextShort = now.isNextShort;
		return old;
	}

	struct FirstPlayer
	{
		bool hasPlayer = false;
		int index = -1;
		int lookups = 0;
	};

	int32_t firstPlayerDevice(void* context) noexcept
	{
		FirstPlayer& player = *static_cast<FirstPlayer*>(context);
		++player.lookups;
		return player.hasPlayer ? player.index : -1;
	}

	// OldWindow::input, copied from the C++ before this port: FirstJoystickOnly, screensaver controls,
	// cancelScreenSaver, keyboard shortcuts and the route to the controller activity and the top GUI.
	struct InputState
	{
		OldRest rest;
		bool renderScreenSaver = false;
		bool nextVideo = false;
		bool launch = false;
		bool stopSaver = false;
		bool wakeEvent = false;
		bool activity = false;
		bool gui = false;
		bool consumed = false;
		int firstPlayerLookups = 0;
		int gameLookups = 0;
	};

	struct InputParams
	{
		int deviceIndex = 0;
		bool firstJoystickOnly = false;
		FirstPlayer firstPlayer;
		bool hasScreenSaver = false;
		bool isActive = false;
		bool controlsEnabled = false;
		std::string behavior;
		bool mappedRightLike = false;
		bool mappedSelect = false;
		bool mappedStart = false;
		int value = 0;
		bool hasCurrentGame = false;
		bool hasControllerActivity = false;
		bool hasGui = false;
		bool keyboardShortcut = false;
	};

	InputState oldInput(const InputParams& params, uint32_t initialIdle, bool initialSleeping, bool initialRender)
	{
		InputState result;
		result.rest.idle = initialIdle;
		result.rest.sleeping = initialSleeping;
		result.renderScreenSaver = initialRender;

		if (params.deviceIndex >= 0 && params.firstJoystickOnly)
		{
			++result.firstPlayerLookups;
			const int first = params.firstPlayer.hasPlayer ? params.firstPlayer.index : -1;
			const int firstIndex = first >= 0 ? first : 0;
			if (params.deviceIndex != firstIndex)
				return result;
		}

		if (params.hasScreenSaver)
		{
			if (params.isActive && params.controlsEnabled &&
			    (params.behavior == "slideshow" || params.behavior == "random video"))
			{
				if (params.mappedRightLike || params.mappedSelect)
				{
					if (params.value != 0)
						result.nextVideo = true;
					result.rest.idle = 0;
					result.consumed = true;
					return result;
				}
				else if (params.mappedStart && params.value != 0)
				{
					++result.gameLookups;
					if (params.hasCurrentGame)
					{
						// cancelScreenSaver()
						result.wakeEvent |= result.rest.wakes();
						if (params.hasScreenSaver && result.renderScreenSaver)
						{
							result.stopSaver = true;
							result.renderScreenSaver = false;
						}
						result.launch = true;
						result.rest.sleeping = true;
					}
				}
			}
		}

		// if (cancelScreenSaver()) return;
		{
			const bool woke = result.rest.wakes();
			if (woke)
				result.wakeEvent = true;
			bool stopped = false;
			if (params.hasScreenSaver && result.renderScreenSaver)
			{
				result.stopSaver = true;
				result.renderScreenSaver = false;
				stopped = true;
			}
			if (stopped || woke)
			{
				result.consumed = true;
				return result;
			}
		}

		if (!params.keyboardShortcut)
		{
			result.activity = params.hasControllerActivity;
			result.gui = params.hasGui;
		}

		return result;
	}

	struct CancelContext
	{
		bool stopped = false;
		bool wakeEvent = false;
	};

	struct GameContext
	{
		bool hasGame = false;
		int calls = 0;
	};

	struct SleepContext
	{
		bool allowSleep = false;
		int calls = 0;
	};

	bool hasCurrentGameCallback(void* context) noexcept
	{
		GameContext& game = *static_cast<GameContext*>(context);
		++game.calls;
		return game.hasGame;
	}

	bool allowSleepCallback(void* context) noexcept
	{
		SleepContext& sleep = *static_cast<SleepContext*>(context);
		++sleep.calls;
		return sleep.allowSleep;
	}

	InputState newInput(const InputParams& params, uint32_t initialIdle, bool initialSleeping, bool initialRender)
	{
		InputState result;
		EsRest rest = { initialIdle, 0, initialSleeping, false };
		result.renderScreenSaver = initialRender;

		FirstPlayer first = params.firstPlayer;
		if (es_window_input_filtered(params.deviceIndex, params.firstJoystickOnly, &first, firstPlayerDevice))
		{
			result.firstPlayerLookups = first.lookups;
			result.rest = oldRest(rest);
			return result;
		}
		result.firstPlayerLookups = first.lookups;

		auto cancel = [&]() -> bool
		{
			const EsCancelScreenSaver plan = es_window_cancel_screensaver(&rest, params.hasScreenSaver, result.renderScreenSaver);
			if (plan.stop)
			{
				result.stopSaver = true;
				result.renderScreenSaver = false;
			}
			if (plan.wakes)
				result.wakeEvent = true;
			return plan.consumed;
		};

		if (params.hasScreenSaver)
		{
			GameContext game = { params.hasCurrentGame, 0 };
			const EsScreenSaverInput action = es_window_screen_saver_input(&rest, true, params.isActive, params.controlsEnabled,
			    view(params.behavior), params.mappedRightLike, params.mappedSelect, params.mappedStart, params.value != 0, &game, hasCurrentGameCallback);
			result.gameLookups = game.calls;
			if (action == ES_SAVER_INPUT_NEXT_VIDEO)
			{
				result.nextVideo = true;
				result.consumed = true;
				result.rest = oldRest(rest);
				return result;
			}
			if (action == ES_SAVER_INPUT_CONSUMED)
			{
				result.consumed = true;
				result.rest = oldRest(rest);
				return result;
			}
			if (action == ES_SAVER_INPUT_LAUNCH)
			{
				cancel();
				result.launch = true;
				es_window_input_force_sleep(&rest);
			}
		}

		if (cancel())
		{
			result.consumed = true;
			result.rest = oldRest(rest);
			return result;
		}

		const EsInputRoute route = es_window_input_route(params.keyboardShortcut, params.hasControllerActivity, params.hasGui);
		result.activity = route.controllerActivity;
		result.gui = route.gui;
		result.rest = oldRest(rest);
		return result;
	}

	void inputs()
	{
		EsRest rest = { 0, 0, false, false };
		FirstPlayer first = { false, -1, 0 };
		check(es_window_input_filtered(-1, true, &first, firstPlayerDevice) == false && first.lookups == 0, "negative device filter");
		check(es_window_input_filtered(0, false, &first, firstPlayerDevice) == false && first.lookups == 0, "disabled filter");
		first.lookups = 0;
		check(es_window_input_filtered(1, true, &first, firstPlayerDevice) == true && first.lookups == 1, "no first player filter");
		first = { true, 1, 0 };
		check(es_window_input_filtered(1, true, &first, firstPlayerDevice) == false && first.lookups == 1, "first player filter");

		// screensaver control edge cases outside the random loops
		GameContext game = { true, 0 };
		rest.idle = 500;
		check(es_window_screen_saver_input(&rest, false, true, true, view(std::string("slideshow")), true, true, true, true, &game, hasCurrentGameCallback) == ES_SAVER_INPUT_NONE,
		    "no screensaver object");
		check(rest.idle == 500 && game.calls == 0, "no screensaver object keeps idle");
		check(es_window_screen_saver_input(&rest, true, true, true, view(std::string("slideshow")), true, false, false, false, &game, hasCurrentGameCallback) ==
		        ES_SAVER_INPUT_CONSUMED,
		    "right released");
		check(rest.idle == 0, "right released resets idle");
		rest.idle = 500;
		check(es_window_screen_saver_input(&rest, true, true, true, view(std::string("slideshow")), true, false, false, true, &game, hasCurrentGameCallback) ==
		        ES_SAVER_INPUT_NEXT_VIDEO,
		    "right pressed");
		check(rest.idle == 0 && game.calls == 0, "right pressed resets idle");
		rest.idle = 500;
		check(es_window_screen_saver_input(&rest, true, true, true, view(std::string("slideshow")), false, false, true, true, &game, hasCurrentGameCallback) ==
		        ES_SAVER_INPUT_LAUNCH,
		    "start launches");
		check(rest.idle == 500 && game.calls == 1, "launch leaves idle to the caller");
		check(es_window_input_route(true, true, true).controllerActivity == false && es_window_input_route(true, true, true).gui == false, "shortcut route");
		check(es_window_input_route(false, true, false).controllerActivity == true && es_window_input_route(false, true, false).gui == false, "activity route");
		check(es_window_input_route(false, false, true).controllerActivity == false && es_window_input_route(false, false, true).gui == true, "gui route");

		static const char* const BEHAVIORS[] = { "", "dim", "black", "slideshow", "random video", "slideshow ", "random" };

		for (int i = 0; i < 40000; ++i)
		{
			InputParams params;
			params.deviceIndex = below(9) - 3;
			params.firstJoystickOnly = below(2) == 0;
			params.firstPlayer.hasPlayer = below(3) != 0;
			params.firstPlayer.index = below(8) - 1;
			params.hasScreenSaver = below(4) != 0;
			params.isActive = below(3) != 0;
			params.controlsEnabled = below(3) != 0;
			params.behavior = one(BEHAVIORS);
			params.mappedRightLike = below(4) == 0;
			params.mappedSelect = below(4) == 0;
			params.mappedStart = below(4) == 0;
			params.value = one<int>({ -1, 0, 1, 2 });
			params.hasCurrentGame = below(2) == 0;
			params.hasControllerActivity = below(2) == 0;
			params.hasGui = below(2) == 0;
			params.keyboardShortcut = below(3) == 0;

			const uint32_t idle = below(4) == 0 ? below(100000) : below(2000);
			const bool sleeping = below(3) == 0;
			const bool rendered = below(2) == 0;

			const InputState old = oldInput(params, idle, sleeping, rendered);
			const InputState now = newInput(params, idle, sleeping, rendered);
			const bool same = old.rest.idle == now.rest.idle && old.rest.sleeping == now.rest.sleeping && old.nextVideo == now.nextVideo && old.launch == now.launch &&
			    old.stopSaver == now.stopSaver && old.wakeEvent == now.wakeEvent && old.activity == now.activity && old.gui == now.gui &&
			    old.consumed == now.consumed && old.renderScreenSaver == now.renderScreenSaver && old.firstPlayerLookups == now.firstPlayerLookups &&
			    old.gameLookups == now.gameLookups;
			check(same, "input dispatch " + std::to_string(params.deviceIndex) + " " + params.behavior + " " + std::to_string(params.value));
		}
	}

	// The old predicates of Window::pages, Window::render and WindowRender.cpp.
	struct OldRenderPlan
	{
		bool hasSurroundings;
		bool help;
		bool statistics;
		bool clock;
		bool controllerActivity;
		bool battery;
	};

	OldRenderPlan oldRenderPlan(size_t stackSize, bool fullScreenMenus, bool isSmallScreen, bool drawFramerate, bool hasFrameData, bool drawClock, bool hasClock,
	    bool showActivity, bool hasActivity, bool renderedHelp, bool hasBattery)
	{
		OldRenderPlan plan;
		plan.hasSurroundings = stackSize < 2 || !fullScreenMenus;
		plan.help = plan.hasSurroundings && !renderedHelp;
		plan.statistics = drawFramerate && hasFrameData;
		plan.clock = drawClock && hasClock && plan.hasSurroundings;
		plan.controllerActivity = showActivity && hasActivity && (stackSize < 2 || !isSmallScreen);
		plan.battery = hasBattery && plan.hasSurroundings;
		return plan;
	}

	struct OldOverlayPlan
	{
		bool notifications;
		bool renderScreenSaver;
		bool screenExtras;
		bool volume;
		bool calibration;
		bool gunAims;
	};

	OldOverlayPlan oldOverlayPlan(bool renderScreenSaver, bool hasVolume, bool volumePopup, bool hasCalibration, bool hasGuns, bool drawGunCrosshair)
	{
		return { !renderScreenSaver, true, !renderScreenSaver, hasVolume && volumePopup, hasCalibration,
			!renderScreenSaver && hasGuns && drawGunCrosshair };
	}

	void renders()
	{
		for (int isMsgBox = 0; isMsgBox < 2; ++isMsgBox)
			for (int isPopup = 0; isPopup < 2; ++isPopup)
				for (int isLoading = 0; isLoading < 2; ++isLoading)
				{
					const EsPage page = es_window_page(isMsgBox, isPopup, isLoading);
					check(page.isPopup == (isMsgBox || isPopup) && page.isLoading == isLoading, "page flags");
				}

		for (int renderSaver = 0; renderSaver < 2; ++renderSaver)
			for (int hasVolume = 0; hasVolume < 2; ++hasVolume)
				for (int popup = 0; popup < 2; ++popup)
					for (int calibration = 0; calibration < 2; ++calibration)
						for (int guns = 0; guns < 2; ++guns)
							for (int crosshair = 0; crosshair < 2; ++crosshair)
							{
								const OldOverlayPlan old = oldOverlayPlan(renderSaver, hasVolume, popup, calibration, guns, crosshair);
								const EsRenderOverlayPlan now =
								    es_window_render_overlay_plan(renderSaver, hasVolume, popup, calibration, guns, crosshair);
								check(old.notifications == now.notifications && old.renderScreenSaver == now.renderScreenSaver &&
								        old.screenExtras == now.screenExtras && old.volume == now.volume && old.calibration == now.calibration &&
								        old.gunAims == now.gunAims,
								    "overlay plan");
							}

		for (int i = 0; i < 10000; ++i)
		{
			std::vector<EsPage> stack(below(6));
			for (auto& page : stack)
				page = { below(3) == 0, below(3) == 0 };
			size_t oldFirst = stack.size() - 1;
			if (stack.size() > 1 && stack.back().isPopup)
				oldFirst = stack.size() - 2;
			if (stack.empty())
				oldFirst = 0;
			const size_t nowFirst = es_window_first_over_game({ stack.data(), stack.size() });
			check(oldFirst == nowFirst, "render only top range");
		}

		for (int i = 0; i < 40000; ++i)
		{
			const size_t stackSize = below(7);
			const bool fullScreenMenus = below(2) == 0;
			const bool isSmallScreen = below(2) == 0;
			const bool drawFramerate = below(2) == 0;
			const bool hasFrameData = below(2) == 0;
			const bool drawClock = below(2) == 0;
			const bool hasClock = below(2) == 0;
			const bool showActivity = below(2) == 0;
			const bool hasActivity = below(2) == 0;
			const bool renderedHelp = below(2) == 0;
			const bool hasBattery = below(2) == 0;
			const OldRenderPlan old = oldRenderPlan(stackSize, fullScreenMenus, isSmallScreen, drawFramerate, hasFrameData, drawClock, hasClock, showActivity,
			    hasActivity, renderedHelp, hasBattery);
			const EsRenderPlan now = es_window_render_plan(stackSize, fullScreenMenus, isSmallScreen, drawFramerate, hasFrameData, drawClock, hasClock,
			    showActivity, hasActivity, renderedHelp, hasBattery);
			const bool same = old.hasSurroundings == now.hasSurroundings && old.help == now.help && old.statistics == now.statistics &&
			    old.clock == now.clock && old.controllerActivity == now.controllerActivity && old.battery == now.battery;
			check(same, "render plan stack " + std::to_string(stackSize));
		}

		// Sleep event with the screensaver allowing or forbidding sleep.
		for (int i = 0; i < 20000; ++i)
		{
			OldRest old;
			old.idle = below(4) == 0 ? below(100000) : below(2000);
			old.sleeping = below(2) == 0;
			old.clock = below(200) - 100;
			const uint32_t limit = below(4) == 0 ? 0 : below(5000);
			const bool hasSaver = below(2) == 0;
			const bool allows = below(2) == 0;
			EsRest rest = rustRest(old);
			const bool expected = old.fallsAsleep(limit, !hasSaver || allows);
			SleepContext context = { allows, 0 };
			const bool falls = es_window_render_sleep(&rest, limit, hasSaver, &context, allowSleepCallback);
			const int expectedCalls = hasSaver ? 1 : 0;
			check(falls == expected && context.calls == expectedCalls && rest.idle == old.idle && rest.clock == old.clock && rest.isSleeping == old.sleeping,
			    "render sleep " + std::to_string(limit));
		}

		check(es_window_blur_enabled(true) && !es_window_blur_enabled(false), "blur setting");
	}

	// The old WindowSplash.cpp reference logic.
	struct PathExistsContext
	{
		bool exists = false;
		int calls = 0;
		std::string path;
	};

	bool pathExistsCallback(void* context, EsText path) noexcept
	{
		PathExistsContext& state = *static_cast<PathExistsContext*>(context);
		++state.calls;
		state.path = text(path);
		return state.exists;
	}

	// The old WindowSplash.cpp reference logic.
	void screenshots()
	{
		static const EsDate ROLLOVERS[] = {
			{ 69, 11, 31, 23, 59, 59 },     // 1969-12-31
			{ 70, 0, 1, 0, 0, 0 },          // 1970-01-01
			{ 99, 11, 31, 23, 59, 59 },     // 1999-12-31
			{ 100, 0, 1, 0, 0, 0 },         // 2000-01-01
			{ 124, 1, 29, 23, 59, 59 },     // leap day
			{ 138, 0, 19, 3, 14, 7 },       // 2038-01-19
			{ 138, 0, 19, 3, 14, 8 },       // 2038-01-19
			{ 200, 2, 1, 0, 0, 0 },         // 2100-03-01
			{ 8099, 11, 31, 23, 59, 59 },   // 9999-12-31
		};
		for (const EsDate& date : ROLLOVERS)
		{
			std::tm tm = {};
			tm.tm_year = date.year;
			tm.tm_mon = date.month;
			tm.tm_mday = date.day;
			tm.tm_hour = date.hour;
			tm.tm_min = date.minute;
			tm.tm_sec = date.second;
			char stamp[32] = { 0 };
			std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &tm);
			const std::string oldName = std::string("ES-") + stamp + ".png";
			std::string nowName;
			es_window_screenshot_name(date, &nowName, Utils::RustText::append);
			check(oldName == nowName, "screenshot rollover " + oldName);
			std::string oldPath, nowPath;
			es_path_combine(view(std::string("/shots/")), view(oldName), &oldPath, Utils::RustText::append);
			es_window_screenshot_path(view(std::string("/shots/")), date, &nowPath, Utils::RustText::append);
			check(oldPath == nowPath, "screenshot rollover path " + oldName);
		}

		for (int i = 0; i < 20000; ++i)
		{
			bool requested = below(2) == 0;
			const bool oldTake = requested;
			if (requested)
				requested = false;
			bool nowRequest = oldTake;
			const bool nowTake = es_window_take_screenshot_request(&nowRequest);
			check(oldTake == nowTake && requested == nowRequest, "screenshot request");

			std::tm tm = {};
			tm.tm_year = 0;
			tm.tm_mon = 0;
			tm.tm_mday = 1;
			tm.tm_hour = 0;
			tm.tm_min = 0;
			tm.tm_sec = 0;
			if (i < 24)
			{
				static const int YEARS[] = { 0, 70, 100, 124, 138, 200, 8099, -1 };
				static const int MONTHS[] = { 0, 1, 11, 12 };
				static const int DAYS[] = { 0, 1, 28, 29, 30, 31, 32 };
				static const int HOURS[] = { 0, 1, 23, 24 };
				static const int SECONDS[] = { 0, 1, 59, 60 };
				tm.tm_year = YEARS[i % 8];
				tm.tm_mon = MONTHS[i / 8 % 4];
				tm.tm_mday = DAYS[below(7)];
				tm.tm_hour = HOURS[below(4)];
				tm.tm_min = 59 - below(60);
				tm.tm_sec = SECONDS[below(4)];
			}
			else
			{
				tm.tm_year = below(8100) - 100;   // 1800..9899
				tm.tm_mon = below(12);
				tm.tm_mday = 1 + below(31);
				tm.tm_hour = below(24);
				tm.tm_min = below(60);
				tm.tm_sec = below(60);
			}

			char stamp[32] = { 0 };
			std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &tm);
			const std::string oldName = std::string("ES-") + stamp + ".png";

			static const char* const FOLDERS[] = { "", "/", "/a", "/a/", "/a//b", "relative/folder", "C:/shots", "/screen shots/" };
			const std::string folder = one(FOLDERS);

			std::string oldPath;
			es_path_combine(view(folder), view(oldName), &oldPath, Utils::RustText::append);

			const EsDate date = { tm.tm_year, tm.tm_mon, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec };
			std::string nowName, nowPath;
			es_window_screenshot_name(date, &nowName, Utils::RustText::append);
			es_window_screenshot_path(view(folder), date, &nowPath, Utils::RustText::append);
			check(oldName == nowName, "screenshot name " + std::to_string(tm.tm_year) + "-" + std::to_string(tm.tm_mon) + "-" + std::to_string(tm.tm_mday));
			check(oldPath == nowPath, "screenshot path " + folder);

			const bool saved = below(2) == 0;
			const std::string name = below(3) == 0 ? "" : "ES-20240101-120000.png";
			const std::string savedLabel = below(4) == 0 ? "" : "SCREENSHOT SAVED";
			const std::string failedLabel = below(4) == 0 ? "" : "SCREENSHOT FAILED";
			const std::string oldMessage = saved ? savedLabel + ": " + name : failedLabel;
			std::string nowMessage;
			es_window_screenshot_message(saved, view(name), view(savedLabel), view(failedLabel), &nowMessage, Utils::RustText::append);
			check(oldMessage == nowMessage, "screenshot message " + std::to_string(saved));
		}

		for (int opacity = 0; opacity < 256; ++opacity)
		{
			const EsEarlyHelpPlan plan = es_window_early_help(static_cast<uint8_t>(opacity));
			const EsEarlyHelpAction expected = opacity == 255 ? ES_EARLY_HELP_NORMAL : (opacity > 0 ? ES_EARLY_HELP_WITH_OPACITY : ES_EARLY_HELP_NOTHING);
			check(plan.action == expected && plan.renderedPrompts, "early help " + std::to_string(opacity));
		}

		for (int i = 0; i < 20000; ++i)
		{
			static const char* const PATHS[] = { "", "/a.png", "logo.png", "/missing.png" };
			const std::string alternate = one(PATHS);
			const bool exists = below(2) == 0;

			PathExistsContext alternateContext = { exists, 0, "" };
			const bool oldUse = alternate != "" && exists;
			const bool nowUse = es_window_use_alternate_splash(view(alternate), &alternateContext, pathExistsCallback);
			check(nowUse == oldUse && alternateContext.calls == (alternate != "" ? 1 : 0), "alternate splash " + alternate);
			check(alternateContext.calls == 0 || alternateContext.path == alternate, "alternate splash path");

			const bool hide = below(3) == 0;
			const bool imageExists = below(2) == 0;
			PathExistsContext customContext = { imageExists, 0, "" };
			const EsCustomSplash expected = hide ? ES_CUSTOM_SPLASH_HIDDEN : (imageExists ? ES_CUSTOM_SPLASH_USE_IMAGE : ES_CUSTOM_SPLASH_USE_CUSTOM);
			const EsCustomSplash counted = es_window_custom_splash(hide, view(alternate), &customContext, pathExistsCallback);
			check(counted == expected && customContext.calls == (hide ? 0 : 1), "custom splash " + alternate);
			check(customContext.calls == 0 || customContext.path == alternate, "custom splash path");
		}

		for (int hasSplash = 0; hasSplash < 2; ++hasSplash)
		{
			check(es_window_splash_create(hasSplash) == (hasSplash == 0), "splash create");
			check(es_window_splash_render(hasSplash) == (hasSplash != 0), "splash render");
			check(es_window_splash_close(hasSplash) == (hasSplash != 0), "splash close");
		}
	}

	struct OldFrames
	{
		int time = 0;
		int count = 0;
		int average = 10;
	};

	bool oldFramesAdd(OldFrames& frames, int delta, OldFrames* counted)
	{
		frames.time += delta;
		frames.count++;
		if (frames.time <= 250)
			return false;
		frames.average = frames.time / frames.count;
		if (counted != nullptr)
			*counted = frames;
		frames.time = 0;
		frames.count = 0;
		return true;
	}

	void updates()
	{
		OldFrames oldFrames;
		EsFrames frames = { 0, 0, 10 };
		for (int i = 0; i < 500; ++i)
		{
			const int delta = below(4) == 0 ? below(400) - 50 : below(50);
			const bool draw = below(2) == 0;
			OldFrames oldCounted;
			const bool oldCountedOk = oldFramesAdd(oldFrames, delta, &oldCounted);
			const bool oldUpdate = oldCountedOk && draw;
			EsFrames counted = {};
			const bool nowUpdate = es_window_update_statistics(&frames, delta, draw, &counted);
			const bool same = oldUpdate == nowUpdate && oldFrames.time == frames.time && oldFrames.count == frames.count && oldFrames.average == frames.average;
			if (oldUpdate)
				check(oldCounted.time == counted.time && oldCounted.count == counted.count && oldCounted.average == counted.average, "statistics counted");
			check(same, "statistics update " + std::to_string(delta));
			if (i % 120 == 119)
			{
				oldFrames = OldFrames();
				frames = { 0, 0, 10 };
			}
		}

		// huge and negative deltas on fresh counters
		for (int delta : { 0x7fffffff, -2000000000, -1, 1 })
		{
			OldFrames of;
			EsFrames nf = { 0, 0, 10 };
			OldFrames oc;
			const bool oldUpdate = oldFramesAdd(of, delta, &oc) && true;
			EsFrames nc = {};
			const bool nowUpdate = es_window_update_statistics(&nf, delta, true, &nc);
			check(oldUpdate == nowUpdate && of.time == nf.time && of.count == nf.count && of.average == nf.average, "statistics edge " + std::to_string(delta));
		}

		// updateClock: negative and huge deltas, wrapping like the old i32 clock
		static const int32_t CLOCKS[] = { INT32_MIN, -1000000, -10, 0, 1, 1000, 2000, INT32_MAX };
		static const int32_t DELTAS[] = { INT32_MIN, -2000000000, -1000, -1, 0, 1, 10, 1000, 2000000000, INT32_MAX };
		for (int i = 0; i < 40000; ++i)
		{
			OldRest old;
			old.idle = below(100000);
			old.sleeping = below(2) == 0;
			old.clock = one(CLOCKS);
			const int32_t delta = one(DELTAS);
			const bool draw = below(3) != 0;
			const bool hasClock = below(3) != 0;
			EsRest rest = rustRest(old);
			bool expected = false;
			if (draw && hasClock)
				expected = old.clockIsLate(delta);

			const bool now = es_window_update_clock(&rest, delta, draw, hasClock);
			const bool same = expected == now && rest.clock == old.clock && rest.idle == old.idle && rest.isSleeping == old.sleeping;
			check(same, "clock update " + std::to_string(old.clock) + " " + std::to_string(delta));
		}

		for (int year : { INT32_MIN, -1, 0, 99, 100, 101, 126, INT32_MAX })
			check(es_window_clock_year_is_set(year) == (year > 100), "clock year " + std::to_string(year));
		check(text(es_window_clock_format(false)) == "%H:%M" && text(es_window_clock_format(true)) == "%I:%M %p", "clock format");
	}
}   // namespace

int main()
{
	inputs();
	renders();
	screenshots();
	updates();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
