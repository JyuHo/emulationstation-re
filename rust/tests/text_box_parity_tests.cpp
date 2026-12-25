// Compares how a text is cut and moved in its rectangle in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldText.h"

#include "utils/RustText.h"
#include "es_rust.h"

#include <cstdio>
#include <random>

namespace
{
	int failures = 0;
	int restarts = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	float measure(void*, EsText text)
	{
		return OldText::width(Utils::RustText::text(text));
	}

	std::string anyText()
	{
		static const char* const PIECES[] = { "a", "Z", " ", "\n", "é", "漢", "🎮", "...", "\xC3", "\x80", "Sonic" };
		std::string text;
		for (int count = below(20); count > 0; --count)
			text += PIECES[below(below(4) == 0 ? 11 : 3)];
		return text;
	}

	void lines()
	{
		const std::string text = anyText();
		const int width = below(8) == 0 ? below(3) - 1 : below(200);
		const bool isCut = below(3) != 0;
		bool oldLong = false;
		const std::string old = OldText::oneLine(text, width, isCut, oldLong);
		std::string now;
		const bool isLong = es_text_one_line(Utils::RustText::view(text), width, isCut, nullptr, measure, &now, Utils::RustText::append);
		check(old == now && oldLong == isLong, "line of " + text + ": " + old + " | " + now);

		const float height = static_cast<float>(below(6) == 0 ? 0 : below(900)) / 7.0f;
		const float line = static_cast<float>(below(500)) / 9.0f;
		const int inside = static_cast<int>(height) - below(10);
		const int mode = below(3);
		const bool sideways = below(2) == 0;
		check(OldText::isMultiline(mode, sideways, height, inside, line) == es_text_has_lines(static_cast<uint8_t>(mode), sideways, height, inside, line), "several lines");
		check(OldText::wholeLines(inside, line) == es_text_whole_lines(inside, line), "whole lines");
	}

	void colors()
	{
		const unsigned int color = generator();
		const auto opacity = static_cast<unsigned char>(below(256));
		check(OldText::fade(color, opacity) == es_color_fade_text(color, opacity), "color");

		const Vector2f parts(static_cast<float>(below(101)) / 100.0f, static_cast<float>(below(101)) / 100.0f);
		unsigned int old[2];
		uint32_t now[2];
		OldText::reflection(color, opacity, parts, old);
		es_image_reflection(color, es_image_opacity(opacity, 255), &parts.x(), now);
		check(old[0] == now[0] && old[1] == now[1], "reflection");
	}

	void same(const OldText::State& old, const EsMoving& now, const std::string& what)
	{
		check(old.offset == now.offset && old.offset2 == now.second && old.time == now.time,
		    what + ": " + std::to_string(old.offset) + " " + std::to_string(old.offset2) + " " + std::to_string(old.time) + " | " + std::to_string(now.offset) + " " + std::to_string(now.second) + " " + std::to_string(now.time));
	}

	void around()
	{
		const bool isList = below(2) == 0;
		const EsMovingLine line = { static_cast<float>(below(9000)) / 7.0f, static_cast<float>(below(6000)) / 7.0f, 20.0f + static_cast<float>(below(9000)) / 7.0f, isList ? 3000.0f : 1000.0f };
		OldText::State old;
		if (below(2) == 0)
			old.time = -5850;
		EsMoving now = { 0, 0, old.time };
		for (int i = 0; i < 60; ++i)
		{
			const int elapsed = below(4) == 0 ? below(9000) : below(50);
			OldText::goAround(old, elapsed, line.length, line.room, line.letters, line.delay, isList);
			es_moving_go_around(&now, elapsed, &line);
			// A list left the text out of its place for a frame at the end of the turn
			if (isList && old.offset > 0 && old.offset2 == 0 && now.offset == 0)
			{
				++restarts;
				check(static_cast<float>(old.offset) >= line.length, "end of the turn");
				old.offset = 0;
			}
			same(old, now, "around");
		}
	}

	void down()
	{
		const int length = below(900);
		const int room = below(600);
		const int delay = below(9000);
		const int speed = 10 + below(300);
		OldText::State old;
		old.time = -delay + speed;
		EsMoving now = es_moving_start(delay, speed);
		for (int i = 0; i < 60; ++i)
		{
			const int elapsed = below(4) == 0 ? below(9000) : below(50);
			OldText::goDown(old, elapsed, length, room, delay, speed);
			es_moving_go_down(&now, elapsed, length, room, delay, speed);
			same(old, now, "down");
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 100000; ++i)
	{
		lines();
		colors();
		around();
		down();
	}

	printf("%d turns of a list restarted a frame earlier\n", restarts);
	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
