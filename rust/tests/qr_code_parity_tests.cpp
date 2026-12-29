// Compares the QR code component, now written in Rust, with the C++ code it replaced (reference/OldQrCode.h).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldQrCode.h"

#include "ComponentState.h"
#include "WidgetRecorder.h"
#include "es_rust_component.h"
#include "es_rust_qr.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number(int limit)
	{
		return below(4) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 7)) / 7.0f;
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

	bool isNear(const Drawing& a, const Drawing& b)
	{
		const auto same = [](float one, float other)
		{ return std::abs(one - other) < 0.001f || one == other; };
		return a.kind == b.kind && a.colors == b.colors && a.numbers.size() == b.numbers.size() && std::equal(a.numbers.begin(), a.numbers.end(), b.numbers.begin(), same);
	}

	std::string describe(const std::string& text)
	{
		std::string out = "\"";
		for (size_t i = 0; i < text.size() && i < 40; ++i)
		{
			const unsigned char c = static_cast<unsigned char>(text[i]);
			if (c >= 32 && c < 127)
				out += static_cast<char>(c);
			else
			{
				char buffer[8];
				snprintf(buffer, sizeof(buffer), "\\x%02X", c);
				out += buffer;
			}
		}
		if (text.size() > 40)
			out += "...";
		out += "\" (" + std::to_string(text.size()) + ")";
		return out;
	}

	const float SIDES[] = { 0.0f, 1.0f, 10.0f, 13.0f, 37.0f, 50.0f, 99.0f, 100.0f, 101.5f, 159.0f, 185.0f, 250.0f, 333.0f, 500.0f, 777.0f, 1000.0f };

	float side()
	{
		return below(3) == 0 ? SIDES[below(static_cast<int>(std::size(SIDES)))] : number(1200);
	}

	struct Case
	{
		OldQrCode::Code old;
		ComponentState now;
		float width = 0.0f;
		float height = 0.0f;
		float positionX = 0.0f;
		float positionY = 0.0f;
		float originX = 0.0f;
		float originY = 0.0f;
		float parentX = 0.0f;
		float parentY = 0.0f;
		bool isOnScreen = true;

		Case()
		{
			es_qr_init(now.get());
		}

		void randomLayout()
		{
			width = side();
			height = side();
			positionX = number(240) - 120.0f;
			positionY = number(240) - 120.0f;
			originX = below(4) == 0 ? 0.0f : (below(3) == 0 ? 1.0f : number(2));
			originY = below(4) == 0 ? 0.0f : (below(3) == 0 ? 1.0f : number(2));
			parentX = number(200);
			parentY = number(200);
			isOnScreen = yes();
			old.width = width;
			old.height = height;
			old.visible = below(8) != 0;
			now->place.size[0] = width;
			now->place.size[1] = height;
			now->place.position[0] = positionX;
			now->place.position[1] = positionY;
			now->place.origin[0] = originX;
			now->place.origin[1] = originY;
			now->place.opacity = static_cast<unsigned char>(yes() ? 255 : below(256));
			now->ambientOpacity = static_cast<unsigned char>(yes() ? 255 : below(256));
			now->place.isVisible = old.visible;
			now->isMoved = true;
		}

		void compare(const std::string& text)
		{
			const bool oldOk = old.setText(text);
			const bool newOk = es_qr_set_text(now.get(), Utils::RustText::view(text));
			check(oldOk == newOk, "setText " + describe(text));

			WidgetRecorder before;
			WidgetRecorder after;
			before.isOnScreen = after.isOnScreen = isOnScreen;
			old.draw(before, parentX, parentY, positionX, positionY, originX, originY);
			after.render(now.get(), parentX, parentY);
			std::erase_if(after.drawings, [](const Drawing& drawing)
			    { return drawing.kind == 'c'; });
			check(std::equal(before.drawings.begin(), before.drawings.end(), after.drawings.begin(), after.drawings.end(), isNear),
			    "drawing " + describe(text));
		}
	};

	void oneCase(const std::string& text)
	{
		Case test;
		test.randomLayout();
		test.compare(text);
	}

	std::string randomText()
	{
		static const char* const ALNUM = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";
		const int kind = below(4);
		int length;
		if (below(8) == 0)
			length = below(400);
		else if (below(16) == 0)
			length = below(900);
		else
			length = below(140);
		std::string text;
		text.reserve(static_cast<size_t>(length));
		for (int i = 0; i < length; ++i)
		{
			if (kind == 0)
				text += static_cast<char>('0' + below(10));
			else if (kind == 1)
				text += ALNUM[below(45)];
			else if (kind == 2)
			{
				int byte = below(256);
				if (byte == 0 && below(6) != 0)
					byte = below(255) + 1;
				text += static_cast<char>(byte);
			}
			else
			{
				// UTF-8 text and control characters
				static const char* const PARTS[] = { "a", "B", "7", " ", "-", ".", "/", ":", "é", "ü", "日", "本", "\t", "\n" };
				text += PARTS[below(static_cast<int>(std::size(PARTS)))];
			}
		}
		return text;
	}

	void knownTexts()
	{
		const std::vector<std::string> texts = {
			"",
			"0",
			"9",
			"00",
			"000",
			"0000",
			"1",
			"HELLO WORLD",
			"HELLO WORLD 1234567890",
			"https://romm.example.com/pair/ABCD-EFGH?token=0123456789",
			"https://example.org/very/long/address/with/many/parts/and?parameters=1&other=two",
			"lowercase and symbols !@#$%^&*()_+[]{}|;',<>?",
			"éàüö",
			"ÉCRAN",
			"日本語のテキスト",
			"🙂",
			std::string("abc\0def", 7),
			std::string("\0abc", 4),
			"HELLO\0WORLD",
			"line one\nline two\tend",
		};
		for (const std::string& text : texts)
			oneCase(text);
	}

	void boundaryTexts()
	{
		for (int length : { 100, 1000, 2330, 2331, 2332, 2953, 2954 })
			oneCase(std::string(static_cast<size_t>(length), 'a'));
		for (int length : { 100, 1000, 5595, 5596, 5597 })
		{
			std::string text(static_cast<size_t>(length), '0');
			for (size_t i = 0; i < text.size(); ++i)
				text[i] = static_cast<char>('0' + i % 10);
			oneCase(text);
		}
		for (int length : { 100, 1000, 3390, 3391, 3392 })
		{
			std::string text(static_cast<size_t>(length), 'A');
			for (size_t i = 0; i < text.size(); ++i)
				text[i] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:"[i % 45];
			oneCase(text);
		}
	}

	void oneComponentAtATime()
	{
		Case test;
		test.randomLayout();
		for (const std::string& text : { std::string("HELLO"), std::string(3000, 'a'), std::string(""), std::string("12345678901234567890"),
		         std::string("https://example.org/pair"), std::string(2500, '7'), std::string("last") })
		{
			test.randomLayout();
			test.compare(text);
		}
	}
}   // namespace

int main()
{
	knownTexts();
	boundaryTexts();
	for (int i = 0; i < 600; ++i)
		oneCase(randomText());
	oneComponentAtATime();
	if (failures != 0)
	{
		printf("%d failures\n", failures);
		return 1;
	}
	printf("qr code parity: OK\n");
	return 0;
}
