// Compares the keyboard to type a text in Rust with the C++ code it replaced (reference/OldTyping.h).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldTyping.h"

#include "ComponentState.h"

#include <cstdio>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	void check(bool same, const char* what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what);
	}

	void checkKeys(const OldTyping::Keyboard& old, EsComponent* now)
	{
		check(old.mShift == es_typing_is_held(now, EsTypingKind::Shift) && old.mAlt == es_typing_is_held(now, EsTypingKind::Alt), "shift and alt");
		for (size_t i = 0; i < old.buttons.size(); ++i)
		{
			const auto& button = old.buttons[i];
			const auto [kind, place, label] = es_typing_key(now, i);
			check(place.column == button.column && place.row == button.row && place.columns == button.columns && place.rows == button.rows, "place of a key");
			check(Utils::RustText::text(label) == button.label, "label of a key");
		}
	}

	std::string name(const EsTypingPressed& pressed)
	{
		switch (pressed.action)
		{
		case EsTypingAction::Write:
			return Utils::RustText::text(pressed.text);
		case EsTypingAction::Accept:
			return "ACCEPT";
		case EsTypingAction::Reset:
			return "RESET";
		case EsTypingAction::Cancel:
			return "CANCEL";
		default:
			return "";
		}
	}

	void keyboards(const std::string& language, bool isMultiLine)
	{
		OldTyping::Keyboard old(language, isMultiLine);
		ComponentState state;
		const size_t count = es_typing_init(state.get(), Utils::RustText::view(language), isMultiLine);
		check(count == old.buttons.size(), "number of keys");
		if (count != old.buttons.size())
			return;

		checkKeys(old, state.get());
		for (int i = 0; i < 5000; ++i)
		{
			if (generator() % 10 == 0)
			{
				old.shiftKeys();
				es_typing_shift(state.get());
			}
			else
			{
				const size_t key = generator() % count;
				old.press(key);
				check(name(es_typing_press(state.get(), key)) == old.written, "what a key does");
			}
			checkKeys(old, state.get());
		}
	}

	// the end of GuiTextEditPopupKeyboard::finishLayout
	void sizes()
	{
		const int32_t screen[2] = { 320 + (int)(generator() % 3600), 240 + (int)(generator() % 2000) };
		const float line = (generator() % 4000) / 37.0f;
		for (const bool isMultiLine : { false, true })
			for (const bool isFull : { false, true })
			{
				const float textHeight = isMultiLine ? line * 4 : line;
				float expected[2] = { (float)screen[0], (float)screen[1] };
				if (!isFull)
				{
					expected[0] = screen[0] * 0.78f;
					expected[1] = isMultiLine ? screen[1] * 0.60f - line + textHeight : screen[1] * 0.60f;
				}

				ComponentState state;
				es_typing_init(state.get(), Utils::RustText::view("en"), isMultiLine);
				float size[2];
				check(es_typing_size(state.get(), &screen, line, isFull, &size) == textHeight, "height of the text");
				check(size[0] == expected[0] && size[1] == expected[1], "size of the window");
			}
	}
}   // namespace

int main()
{
	for (const char* language : { "", "en_US", "fr", "fr_CA", "FR_fr", "ko_KR", "ko", "de_DE", "zh_CN" })
		for (const bool isMultiLine : { false, true })
			keyboards(language, isMultiLine);
	for (int i = 0; i < 20000; ++i)
		sizes();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
