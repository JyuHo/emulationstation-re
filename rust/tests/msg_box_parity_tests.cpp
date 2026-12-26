// Compares the window of a message in Rust with the C++ code it replaced: GuiMsgBox.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "ComponentState.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float length(int limit)
	{
		return static_cast<float>(below(limit * 16)) / 16.0f;
	}

	void check(bool same, const char* what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what);
	}

	std::string oldPicture(int icon, const EsMessageHints& hints)
	{
		std::string imageFile;
		switch (icon)
		{
		case 1:
			imageFile = ":/info.svg";
			break;
		case 2:
			imageFile = ":/question.svg";
			break;
		case 3:
			imageFile = ":/warning.svg";
			break;
		case 4:
			imageFile = ":/alert.svg";
			break;
		default:
			if (hints.isQuestion || hints.isYes)
				imageFile = ":/question.svg";
			else if (hints.isOk)
			{
				if (!hints.hasChoice)
					imageFile = ":/info.svg";
				else
					imageFile = ":/question.svg";
			}
			break;
		}
		return imageFile;
	}

	void checkPictures()
	{
		for (int icon = 0; icon < 5; ++icon)
			for (int bits = 0; bits < 16; ++bits)
			{
				const EsMessageHints hints = { (bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0, (bits & 8) != 0 };
				check(Utils::RustText::text(es_message_picture(static_cast<EsMessageIcon>(icon), hints)) == oldPicture(icon, hints), "picture");
			}
	}

	// which button the constructor of GuiMsgBox chose to go back, and when its input() pressed it
	void checkButtons()
	{
		for (int count = 1; count <= 3; ++count)
			for (int bits = 0; bits < 8 * 64; ++bits)
			{
				const bool refuses[3] = { (bits & 64) != 0, (bits & 128) != 0, (bits & 256) != 0 };
				int back = 0;
				if (count > 1)
				{
					while (back < count && !refuses[back])
						++back;
					back = std::min(back, count - 1);
				}

				const EsMessagePress press = { (bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0, (bits & 8) != 0, (bits & 16) != 0, (bits & 32) != 0 };
				const bool isFirst = press.isKeyboard && !press.isConfigured && press.isDown && press.isPlainKey;
				const bool closes = isFirst || ((press.isBack && press.isDown) || (press.isConfigured == false && press.isButton));

				ComponentState window;
				es_message_init(window.get(), { refuses, static_cast<size_t>(count) });
				check(es_message_button(window.get(), press) == (closes ? back : -1), "button to go back");
			}
	}

	void checkSizes()
	{
		const EsMenuScreen screen = below(2) == 0 ? EsMenuScreen{ 1920, 1080 } : EsMenuScreen{ 100 + below(3000), 100 + below(2000) };
		const double padding = screen.width * 0.01;
		const bool hasPicture = below(2) == 0;
		const EsMessageParts parts = { { length(screen.width), length(screen.height) }, { length(screen.width), length(200) }, hasPicture ? length(100) : 0 };

		const float buttonsWidth = length(screen.width + 100);
		check(es_message_is_stacked(screen, buttonsWidth) == (buttonsWidth > screen.width - 4 * padding), "stacked buttons");

		float width = screen.width * 0.6f;
		const float minWidth = screen.width * 0.3f;
		if (parts.buttons[0] > width)
			width = parts.buttons[0];
		if (parts.text[0] < width && parts.buttons[0] < width)
		{
			width = std::max(parts.buttons[0], (float)(parts.text[0] + 3 * padding));
			if (hasPicture)
				width += parts.picture + 2 * padding;
			width = std::max(width, minWidth);
		}
		check(es_message_width(screen, &parts, hasPicture) == width, "width");

		const float line = length(100);
		const float msgHeight = std::max(line, parts.text[1] * 1.225f);
		float expected[2] = { (float)screen.width, (float)screen.height };
		const bool fits = !(msgHeight + parts.buttons[1] > screen.height);
		if (fits)
		{
			expected[0] = width + padding * 2;
			expected[1] = msgHeight + parts.buttons[1];
		}
		float size[2];
		check(es_message_size(screen, &parts, width, line, &size) == fits, "whole screen");
		check(size[0] == expected[0] && size[1] == expected[1], "size");

		const float wholeText = screen.width - parts.picture - 4 * padding;
		check(es_message_whole_text(screen, parts.picture) == wholeText, "text on the whole screen");
		const float textWidth = size[0] - padding * 2;
		check(es_message_text_width(screen, size[0]) == textWidth, "width of the text");
		for (const bool isSmall : { false, true })
		{
			const float part = (parts.picture + (isSmall ? 5 : 2) * padding) / size[0];
			check(es_message_picture_part(screen, parts.picture, size[0], isSmall) == part, "part of the picture");
		}
	}
}   // namespace

int main()
{
	checkPictures();
	checkButtons();
	for (int i = 0; i < 2000000; ++i)
		checkSizes();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
