// Compares the text input popup and its keyboard in Rust with the C++ code they replaced:
// GuiTextEditPopup.cpp, GuiTextEditPopupKeyboardInput.cpp and GuiTextEditPopupKeyboardFinish.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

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

	bool sameFloat(float a, float b)
	{
		uint32_t x = 0;
		uint32_t y = 0;
		std::memcpy(&x, &a, sizeof x);
		std::memcpy(&y, &b, sizeof y);
		return x == y;
	}

	// GuiTextEditPopup::GuiTextEditPopup
	struct OldPopupLayout
	{
		float textHeight;
		float size[2];
		float position[2];
	};

	OldPopupLayout oldPopupLayout(int screenWidth, int screenHeight, float titleHeight, float lineHeight, float buttonsHeight, bool isMultiLine)
	{
		float textHeight = lineHeight;
		if (isMultiLine)
			textHeight *= 6;
		OldPopupLayout layout = {};
		layout.textHeight = textHeight;
		layout.size[0] = screenWidth * 0.5f;
		layout.size[1] = titleHeight + textHeight + buttonsHeight + 40;
		layout.position[0] = (screenWidth - layout.size[0]) / 2;
		layout.position[1] = (screenHeight - layout.size[1]) / 2;
		return layout;
	}

	// GuiTextEditPopup::onSizeChanged
	struct OldPopupResize
	{
		float textWidth;
		float titleRow;
		float buttonsRow;
	};

	OldPopupResize oldPopupResize(float width, float height, float titleHeight, float buttonsHeight)
	{
		OldPopupResize resize = {};
		resize.textWidth = width - 40;
		resize.titleRow = titleHeight / height;
		resize.buttonsRow = buttonsHeight / height;
		return resize;
	}

	// GuiTextEditPopupKeyboard::onSizeChanged
	struct OldOskLayout
	{
		float paddingX;
		float paddingY;
		float textWidth;
		float titleRow;
		float textRow;
	};

	OldOskLayout oldOskLayout(int screenWidth, float width, float titleHeight, float textHeight)
	{
		const float paddingX = screenWidth * 0.02f;
		const float paddingY = screenWidth * 0.01f;
		OldOskLayout layout = {};
		layout.paddingX = paddingX;
		layout.paddingY = paddingY;
		layout.textWidth = width - (2 * paddingX);
		layout.titleRow = titleHeight + paddingY;
		layout.textRow = textHeight + 2 * paddingY;
		return layout;
	}

	struct OldOskKeyboard
	{
		float width;
		float height;
		float x;
		float y;
	};

	OldOskKeyboard oldOskKeyboard(int screenWidth, float width, float keyboardHeight, float keyboardY)
	{
		const float paddingX = screenWidth * 0.02f;
		const float paddingY = screenWidth * 0.01f;
		OldOskKeyboard keyboard = {};
		keyboard.width = width - paddingX - paddingX;
		keyboard.height = keyboardHeight - paddingY;
		keyboard.x = paddingX;
		keyboard.y = keyboardY;
		return keyboard;
	}

	// GuiTextEditPopupKeyboard::input
	struct OldAction
	{
		bool isUsed = false;
		bool accepts = false;
		bool resets = false;
		bool deletes = false;
		bool spaces = false;
		bool shifts = false;
	};

	OldAction oldKeyboardInput(bool isKeyboard, bool isEscape, int value, bool isStart, bool isBack, bool isPageUp, bool isPageDown, bool isY, bool isX, bool hasOk)
	{
		OldAction action;
		const bool pressed = value != 0;
		if (isStart && pressed)
		{
			action.accepts = hasOk;
			action.isUsed = true;
			return action;
		}
		if (isKeyboard && isEscape)
		{
			action.isUsed = true;
			return action;
		}
		if (isBack && pressed)
		{
			action.isUsed = true;
			return action;
		}
		if (isPageUp && pressed)
			action.deletes = true;
		if (isPageDown && pressed)
			action.spaces = true;
		if (isY && pressed)
			action.shifts = true;
		if (isX && pressed && hasOk)
		{
			action.resets = true;
			action.isUsed = true;
		}
		return action;
	}

	// GuiTextEditPopupKeyboard::finishLayout callback
	enum class OldTarget
	{
		None,
		Text,
		Keyboard,
		KeyboardCursor,
	};

	struct OldNavigation
	{
		OldTarget target;
		int cursor[2];
	};

	OldNavigation oldNavigate(bool isDown, bool isUp, bool isLeft, bool isRight, bool isKeyboardSelected, int cursorX, int cursorY, int columns)
	{
		if (isDown)
			return { OldTarget::Text, { cursorX, cursorY } };
		if (isUp)
			return { OldTarget::Keyboard, { cursorX, cursorY } };
		if (!isKeyboardSelected)
			return { OldTarget::None, { cursorX, cursorY } };
		if (isLeft)
			return { OldTarget::KeyboardCursor, { columns - 1, cursorY } };
		if (isRight)
			return { OldTarget::KeyboardCursor, { 0, cursorY } };
		return { OldTarget::None, { cursorX, cursorY } };
	}

	OldTarget oldTargetOf(EsTextPopupTarget target)
	{
		switch (target)
		{
		case EsTextPopupTarget::Text:
			return OldTarget::Text;
		case EsTextPopupTarget::Keyboard:
			return OldTarget::Keyboard;
		case EsTextPopupTarget::KeyboardCursor:
			return OldTarget::KeyboardCursor;
		case EsTextPopupTarget::None:
		default:
			return OldTarget::None;
		}
	}

	// GuiTextEditPopupKeyboard::finishLayout placement
	struct OldFinish
	{
		float position[2];
		bool animates;
	};

	OldFinish oldFinish(int screenWidth, int screenHeight, float width, float height, bool isMultiLine)
	{
		OldFinish finish = {};
		finish.position[0] = (screenWidth - width) / 2;
		finish.position[1] = (screenHeight - height) / 2;
		finish.animates = !isMultiLine;
		return finish;
	}

	// The help prompts of both popups
	enum class OldPrompt
	{
		Back,
		Reset,
		Shift,
		Ok,
		Space,
		Delete,
	};

	std::vector<OldPrompt> oldHelpPrompts(bool isKeyboard, bool hasOk)
	{
		std::vector<OldPrompt> prompts;
		if (!isKeyboard)
		{
			prompts.push_back(OldPrompt::Back);
			return prompts;
		}
		if (hasOk)
			prompts.push_back(OldPrompt::Reset);
		prompts.push_back(OldPrompt::Shift);
		prompts.push_back(OldPrompt::Ok);
		prompts.push_back(OldPrompt::Back);
		prompts.push_back(OldPrompt::Space);
		prompts.push_back(OldPrompt::Delete);
		return prompts;
	}

	OldPrompt oldPromptOf(EsTextPopupPrompt prompt)
	{
		switch (prompt)
		{
		case EsTextPopupPrompt::Back:
			return OldPrompt::Back;
		case EsTextPopupPrompt::Reset:
			return OldPrompt::Reset;
		case EsTextPopupPrompt::Shift:
			return OldPrompt::Shift;
		case EsTextPopupPrompt::Ok:
			return OldPrompt::Ok;
		case EsTextPopupPrompt::Space:
			return OldPrompt::Space;
		case EsTextPopupPrompt::Delete:
			return OldPrompt::Delete;
		}
		return OldPrompt::Back;
	}

	void checkLayouts()
	{
		const int edgeWidths[] = { 0, 1, 320, 640, 1280, 1920, 3840 };
		const int edgeHeights[] = { 0, 1, 240, 480, 1080, 2160 };
		for (int i = 0; i < 200000; ++i)
		{
			const int screenWidth = i < 49 ? edgeWidths[i % 7] : 1 + below(5000);
			const int screenHeight = i < 49 ? edgeHeights[i % 6] : 1 + below(4000);
			const float titleHeight = length(400);
			const float lineHeight = length(400);
			const float buttonsHeight = length(300);
			const bool isMultiLine = below(2) == 0;

			const OldPopupLayout oldLayout = oldPopupLayout(screenWidth, screenHeight, titleHeight, lineHeight, buttonsHeight, isMultiLine);
			const EsMenuScreen screen = { screenWidth, screenHeight };
			const EsTextPopupLayout layout = es_text_popup_layout(screen, titleHeight, lineHeight, buttonsHeight, isMultiLine);
			check(sameFloat(layout.textHeight, oldLayout.textHeight), "text height of the popup");
			check(sameFloat(layout.size[0], oldLayout.size[0]) && sameFloat(layout.size[1], oldLayout.size[1]), "size of the popup");
			check(sameFloat(layout.position[0], oldLayout.position[0]) && sameFloat(layout.position[1], oldLayout.position[1]), "position of the popup");

			const float width = length(4000);
			const float height = i < 49 && screenHeight == 0 ? 0.0f : 1 + length(2000);
			const OldPopupResize oldResize = oldPopupResize(width, height, titleHeight, buttonsHeight);
			const EsTextPopupResize resize = es_text_popup_resize(width, height, titleHeight, buttonsHeight);
			check(sameFloat(resize.textWidth, oldResize.textWidth), "width of the text of the popup");
			if (height > 0)
				check(sameFloat(resize.titleRow, oldResize.titleRow) && sameFloat(resize.buttonsRow, oldResize.buttonsRow), "rows of the popup");

			const float ownWidth = length(3000);
			const float ownHeight = length(2000);
			const OldFinish oldEnd = oldFinish(screenWidth, screenHeight, ownWidth, ownHeight, isMultiLine);
			const float ownSize[2] = { ownWidth, ownHeight };
			const EsTextPopupFinish end = es_text_popup_finish(screen, ownSize, isMultiLine);
			check(sameFloat(end.position[0], oldEnd.position[0]) && sameFloat(end.position[1], oldEnd.position[1]), "end position of the keyboard popup");
			check(end.animates == oldEnd.animates, "animation of the keyboard popup");
		}
	}

	void checkBack()
	{
		const int values[] = { 0, 1, -1, 2, -2, 1000, -1000, INT32_MIN, INT32_MAX };
		for (const bool isBack : { false, true })
			for (const int value : values)
				check(es_text_popup_closes_on_back(isBack, value) == (isBack && value != 0), "back closes the popup");
	}

	void checkOsk()
	{
		const int edgeWidths[] = { 0, 1, 320, 640, 1280, 1920, 3840 };
		for (int i = 0; i < 200000; ++i)
		{
			const int screenWidth = i < 49 ? edgeWidths[i % 7] : 1 + below(5000);
			const float width = length(4000);
			const float titleHeight = length(400);
			const float textHeight = length(1000);
			const float keyboardHeight = length(1000);
			const float keyboardY = length(1000) - 500.0f;

			const OldOskLayout oldLayout = oldOskLayout(screenWidth, width, titleHeight, textHeight);
			const EsTextPopupOskLayout layout = es_text_popup_osk_layout(screenWidth, width, titleHeight, textHeight);
			check(sameFloat(layout.paddingX, oldLayout.paddingX) && sameFloat(layout.paddingY, oldLayout.paddingY), "padding of the keyboard");
			check(sameFloat(layout.textWidth, oldLayout.textWidth), "width of the text of the keyboard");
			check(sameFloat(layout.titleRow, oldLayout.titleRow) && sameFloat(layout.textRow, oldLayout.textRow), "rows of the keyboard");

			const OldOskKeyboard oldKeyboard = oldOskKeyboard(screenWidth, width, keyboardHeight, keyboardY);
			const EsTextPopupOskKeyboard keyboard = es_text_popup_osk_keyboard(screenWidth, width, keyboardHeight, keyboardY);
			check(sameFloat(keyboard.width, oldKeyboard.width) && sameFloat(keyboard.height, oldKeyboard.height), "size of the grid of keys");
			check(sameFloat(keyboard.x, oldKeyboard.x) && sameFloat(keyboard.y, oldKeyboard.y), "position of the grid of keys");
		}
	}

	void checkKeyboardInput()
	{
		const int values[] = { 0, 1, -1, 2, -7, INT32_MIN, INT32_MAX };
		for (int bits = 0; bits < 512; ++bits)
		{
			const bool isKeyboard = (bits & 1) != 0;
			const bool isEscape = (bits & 2) != 0;
			const bool isStart = (bits & 4) != 0;
			const bool isBack = (bits & 8) != 0;
			const bool isPageUp = (bits & 16) != 0;
			const bool isPageDown = (bits & 32) != 0;
			const bool isY = (bits & 64) != 0;
			const bool isX = (bits & 128) != 0;
			const bool hasOk = (bits & 256) != 0;
			for (const int value : values)
			{
				const OldAction old = oldKeyboardInput(isKeyboard, isEscape, value, isStart, isBack, isPageUp, isPageDown, isY, isX, hasOk);
				const EsTextPopupPress press = { isKeyboard, isEscape, value, isStart, isBack, isPageUp, isPageDown, isY, isX, hasOk };
				const EsTextPopupAction action = es_text_popup_keyboard_input(press);
				check(action.isUsed == old.isUsed, "use of a control key");
				check(action.accepts == old.accepts, "accept of a control key");
				check(action.resets == old.resets, "reset of a control key");
				check(action.deletes == old.deletes, "delete of a control key");
				check(action.spaces == old.spaces, "space of a control key");
				check(action.shifts == old.shifts, "shift of a control key");
			}
		}
	}

	void checkNavigation()
	{
		const int cursorXs[] = { -1, 0, 1, 6, 12, 13, 100 };
		const int cursorYs[] = { -2, 0, 1, 4 };
		const int columns[] = { 0, 1, 2, 13 };
		for (int bits = 0; bits < 32; ++bits)
		{
			const bool isDown = (bits & 1) != 0;
			const bool isUp = (bits & 2) != 0;
			const bool isLeft = (bits & 4) != 0;
			const bool isRight = (bits & 8) != 0;
			const bool isKeyboardSelected = (bits & 16) != 0;
			for (const int cursorX : cursorXs)
				for (const int cursorY : cursorYs)
					for (const int count : columns)
					{
						const OldNavigation old = oldNavigate(isDown, isUp, isLeft, isRight, isKeyboardSelected, cursorX, cursorY, count);
						const EsTextPopupNavPress press = { isDown, isUp, isLeft, isRight, isKeyboardSelected, cursorX, cursorY, count };
						const EsTextPopupNavigation navigation = es_text_popup_navigate(press);
						check(oldTargetOf(navigation.target) == old.target, "target of a direction");
						check(navigation.cursor[0] == old.cursor[0] && navigation.cursor[1] == old.cursor[1], "cursor of a direction");
					}
		}
	}

	void checkPrompts()
	{
		for (const bool isKeyboard : { false, true })
			for (const bool hasOk : { false, true })
			{
				std::vector<EsTextPopupPrompt> prompts;
				es_text_popup_help_prompts(isKeyboard, hasOk, &prompts, [](void* out, EsTextPopupPrompt prompt)
				    { static_cast<std::vector<EsTextPopupPrompt>*>(out)->push_back(prompt); });
				const std::vector<OldPrompt> old = oldHelpPrompts(isKeyboard, hasOk);
				check(prompts.size() == old.size(), "number of help prompts");
				const size_t count = prompts.size() < old.size() ? prompts.size() : old.size();
				for (size_t i = 0; i < count; ++i)
					check(oldPromptOf(prompts[i]) == old[i], "help prompt");
			}
	}
}   // namespace

int main()
{
	checkLayouts();
	checkBack();
	checkOsk();
	checkKeyboardInput();
	checkNavigation();
	checkPrompts();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
