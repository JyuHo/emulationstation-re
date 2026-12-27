// Compares the main window and its loop in Rust with the C++ code they replaced: Window*.cpp and MainLoop.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "es_rust_main_window.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261227);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const char* what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what);
	}

	// Window::update, Window::render and Window::cancelScreenSaver
	void rest()
	{
		EsRest now = { 0, 0, false, false };
		unsigned int mTimeSinceLastInput = 0;
		int mClockElapsed = 0;
		bool mSleeping = false, mNormalizeNextUpdate = false;
		const unsigned int screensaverTime = below(4) == 0 ? 0 : below(5000);

		for (int step = 0; step < 40; ++step)
		{
			if (below(8) == 0)
				mNormalizeNextUpdate = now.isNextShort = true;

			int deltaTime = below(3) == 0 ? below(2000) : 16;
			const int average = below(40);
			const int passed = es_rest_advance(&now, deltaTime, average);
			if (mNormalizeNextUpdate)
			{
				mNormalizeNextUpdate = false;
				if (deltaTime > average)
					deltaTime = average;
			}
			check(passed == deltaTime, "time of an update");

			mClockElapsed -= deltaTime;
			const bool isLate = mClockElapsed <= 0;
			if (isLate)
				mClockElapsed = 1000;
			check(es_rest_clock_is_late(&now, passed) == isLate, "clock");
			mTimeSinceLastInput += deltaTime;

			const bool isLong = mTimeSinceLastInput >= screensaverTime && screensaverTime != 0;
			check(es_rest_is_long(&now, screensaverTime) == isLong, "start of the screensaver");
			const bool isAllowed = below(3) != 0;
			const bool falls = isLong && isAllowed && !mSleeping;
			mSleeping = mSleeping || falls;
			check(es_rest_falls_asleep(&now, screensaverTime, isAllowed) == falls, "sleep");

			if (below(10) == 0)
			{
				check(es_rest_wakes(&now) == mSleeping, "wake");
				mTimeSinceLastInput = 0;
				mSleeping = false;
			}
			check(now.isSleeping == mSleeping && now.idle == mTimeSinceLastInput, "state");
		}
	}

	std::string oldLayers(const std::vector<EsPage>& stack, bool hasPicture)
	{
		std::string drawn;
		const auto page = [&](size_t place)
		{ drawn += std::to_string(place) + " "; };
		if (stack.empty())
			return "reset ";

		const size_t top = stack.size() - 1;
		if (!hasPicture)
			page(0);
		if (top == 0)
			return drawn + "reset ";

		if (stack[top].isLoading && stack.size() > 2)
		{
			drawn += "shade ";
			page(top - 1);
			if (stack[top].isPopup)
				drawn += "blur ";
			page(top);
			return drawn;
		}
		if (stack[top].isPopup && stack.size() > 2)
			page(top - 1);
		drawn += "shade ";
		if (stack[top].isPopup)
			drawn += "blur ";
		page(top);
		return drawn;
	}

	void layers()
	{
		std::vector<EsPage> stack(below(6));
		for (auto& page : stack)
			page = { below(3) == 0, below(3) == 0 };

		const bool hasPicture = below(2) == 0;
		std::string drawn;
		es_window_layers({ stack.data(), stack.size() }, hasPicture, &drawn, [](void* out, EsLayer layer, size_t page)
		    {
			static const char* const NAMES[] = { "", "shade ", "blur ", "reset " };
			auto& text = *static_cast<std::string*>(out);
			text += layer == EsLayer::Page ? std::to_string(page) + " " : NAMES[static_cast<size_t>(layer)]; });
		check(drawn == oldLayers(stack, hasPicture), "layers");

		if (stack.empty())
			return;
		size_t first = stack.size() - 1;
		if (stack.size() > 1 && stack.back().isPopup)
			first = stack.size() - 2;
		check(es_window_first_over_game({ stack.data(), stack.size() }) == first, "pages over a game");
	}

	void statistics()
	{
		const auto memory = []
		{ return static_cast<float>(below(1 << 30)) / 1024.0f / 1024.0f; };
		const EsFrames frames = { 1 + below(400), 1 + below(60), 0 };
		const EsStatistics now = { memory(), memory(), memory(), memory(), static_cast<size_t>(below(4096)), below(50), generator(), generator(), generator(), generator() };

		std::string speed, text;
		es_frames_speed(&frames, &speed, Utils::RustText::append);
		std::stringstream ss;
		ss << std::fixed << std::setprecision(2) << speed;
		ss << "\nFont VRAM: " << now.fontMemory << " Tex VRAM: " << now.textureMemory << " Cached Tex RAM: " << now.cachedMemory << " Known Tex: " << now.knownMemory << " Max VRAM: " << now.maxMemory << " Queued : " << now.queued;
		ss << "\nDraws: " << now.draws << " Quads: " << now.quads << " (single " << now.singleDraws << ", indexed " << now.indexedDraws << ")";
		es_window_statistics(&frames, &now, &text, Utils::RustText::append);
		check(ss.str() == text, "statistics");
	}

	// runMainLoop
	void loop()
	{
		const int screenSaverTimeout = below(3) == 0 ? below(3000) : 0;
		static const int MODES[] = { 200, 3000, 10000 };
		const EsPowerSaver saver = { MODES[below(3)], below(5000) - 1 };
		const bool state = below(2) == 0;
		const int still = below(12000);

		const bool screenSaverWait = screenSaverTimeout > 0;
		const bool ps_standby = !screenSaverWait && state && still > saver.mode;
		const int time = screenSaverWait ? screenSaverTimeout : (ps_standby ? saver.timeout : 0);
		const EsWait wait = es_loop_wait(screenSaverTimeout, state ? &saver : nullptr, still);
		check(wait.time == time && wait.isStandby == ps_standby, "wait");

		const int fpsLimit = below(4) == 0 ? 0 : below(200);
		const bool drawFrame = below(2) == 0;
		const int processDuration = below(40);
		int pause = 0;
		if (fpsLimit > 0 || !drawFrame)
		{
			const int frameTime = fpsLimit > 0 ? (1000 + fpsLimit / 2) / fpsLimit : 16;
			const int timeToWait = frameTime - processDuration;
			if (processDuration < frameTime && timeToWait > 0 && timeToWait < 100)
				pause = timeToWait;
		}
		check(es_loop_pause(fpsLimit, drawFrame, processDuration) == pause, "pause");
	}

	using Bars = std::vector<std::vector<int>>;

	Bars bars(const int32_t (&from)[4][4])
	{
		Bars result;
		for (const auto& bar : from)
			result.emplace_back(std::begin(bar), std::end(bar));
		return result;
	}

	// Window::renderSindenBorders
	void borders()
	{
		static const std::string MODES[] = { "", "normal", "hidden", "force", "gameonly" };
		static const std::string SIZES[] = { "", "thin", "medium", "big" };
		static const std::string COLORS[] = { "", "red", "green", "blue", "white", "pink" };
		static const std::string RATIOS[] = { "", "4:3", "16:9" };
		const std::string mode = MODES[below(5)], bordersize = SIZES[below(4)], bordersColor = COLORS[below(6)], ratio = RATIOS[below(3)];
		const int32_t screen[2] = { 320 + below(3600), 200 + below(2000) };
		const bool isNeeded = below(2) == 0;

		bool drawGunBorders = isNeeded;
		if (drawGunBorders && (mode == "hidden" || mode == "gameonly"))
			drawGunBorders = false;
		if (mode == "force")
			drawGunBorders = true;

		using Utils::RustText::view;
		const EsGunBorderStyle style = { view(mode), view(bordersize), view(bordersColor), view(ratio) };
		EsGunBorders found;
		const bool isShown = es_gun_borders(&style, isNeeded, &screen, &found);
		check(isShown == drawGunBorders, "borders shown");
		if (!isShown || !drawGunBorders)
			return;

		const int width = screen[0], height = screen[1];
		int outer = ceil(width * 0.00f), inner = ceil(width * 0.02f);
		if (bordersize == "thin")
			inner = ceil(width * 0.01f);
		else if (bordersize == "big")
			outer = ceil(width * 0.01f);
		unsigned int color = 0xFFFFFFFF;
		if (bordersColor == "red")
			color = 0xFF0000FF;
		if (bordersColor == "green")
			color = 0x00FF00FF;
		if (bordersColor == "blue")
			color = 0x0000FFFF;
		const int borderWidth = ratio == "4:3" ? height / 3 * 4 : width;
		const int offset = ratio == "4:3" ? (width - borderWidth) / 2 : 0;

		const Bars oldOuter = { { offset, 0, borderWidth, outer }, { offset + borderWidth - outer, 0, outer, height }, { offset, height - outer, borderWidth, outer }, { offset, 0, outer, height } };
		const Bars oldInner = { { offset + outer, outer, borderWidth - outer * 2, inner }, { offset + borderWidth - outer - inner, outer, inner, height - outer * 2 }, { offset + outer, height - outer - inner, borderWidth - outer * 2, inner }, { offset + outer, outer, inner, height - outer * 2 } };
		check(bars(found.outer) == oldOuter && bars(found.inner) == oldInner, "places of the borders");
		check(found.color == color && found.margin[0] == offset + outer + inner && found.margin[1] == outer + inner, "color and margin of the borders");
	}

	void aims()
	{
		static const std::vector<unsigned int> COLORS = { 0xFFFFFF00, 0xFFFF00FF, 0xFF00FFFF, 0xFF0000FF, 0xFFFF0000, 0xFF00FF00 };
		const size_t count = 1 + below(8), gun = below(static_cast<int>(count));
		const bool isPressed = below(2) == 0;
		unsigned int color = count == 1 ? 0xFFFFFFFF : COLORS[gun % COLORS.size()];
		if (isPressed)
			color = es_color_mix(color, COLORS[(gun + 3) % COLORS.size()], 0.5);
		check(es_gun_aim_color(gun, count, isPressed) == color, "aim of a gun");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 40000; ++i)
	{
		rest();
		layers();
		statistics();
		loop();
		borders();
		aims();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
