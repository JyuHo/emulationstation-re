#pragma once
// The C++ code that es-utils/src/text_keyboard.rs replaced: GuiTextEditPopupKeyboard*.cpp and KeyboardLayout*.cpp.
// The buttons only keep their labels, and the texts are not translated.

#include "es_rust.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

namespace OldTyping
{
	using KeyboardLayout = std::vector<std::vector<const char*>>;
	constexpr unsigned int BUTTON_LAYER_SIZE = 4;

	inline const KeyboardLayout& getUsKeyboardLayout()
	{
		static const KeyboardLayout layout = {

			{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "_", "+", "DEL" },
			{ "!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "-", "=", "DEL" },
			{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "_", "+", "DEL" },
			{ "!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "-", "=", "DEL" },

			{ "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "{", "}", "OK" },
			{ "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "[", "]", "OK" },
			{ "à", "ä", "è", "ë", "ì", "ï", "ò", "ö", "ù", "ü", "¨", "¿", "OK" },
			{ "à", "ä", "è", "ë", "ì", "ï", "ò", "ö", "ù", "ü", "¨", "¿", "OK" },

			{ "a", "s", "d", "f", "g", "h", "j", "k", "l", ";", "\"", "|", "-rowspan-" },
			{ "A", "S", "D", "F", "G", "H", "J", "K", "L", ":", "'", "\\", "-rowspan-" },
			{ "á", "â", "é", "ê", "í", "î", "ó", "ô", "ú", "û", "ñ", "¡", "-rowspan-" },
			{ "á", "â", "é", "ê", "í", "î", "ó", "ô", "ú", "û", "ñ", "¡", "-rowspan-" },

			{ "~", "z", "x", "c", "v", "b", "n", "m", ",", ".", "?", "ALT", "-colspan-" },
			{ "`", "Z", "X", "C", "V", "B", "N", "M", "<", ">", "/", "ALT", "-colspan-" },
			{ "€", "", "", "", "", "", "", "", "", "", "", "ALT", "-colspan-" },
			{ "€", "", "", "", "", "", "", "", "", "", "", "ALT", "-colspan-" },

			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" },
			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" },
			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" },
			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" }
		};

		return layout;
	}

	inline const KeyboardLayout& getFrKeyboardLayout()
	{
		static const KeyboardLayout layout = {
			{ "&", "é", "\"", "'", "(", "#", "è", "!", "ç", "à", ")", "-", "DEL" },
			{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "@", "_", "DEL" },
			{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "@", "_", "DEL" },
			{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "@", "_", "DEL" },

			{ "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", "^", "$", "OK" },
			{ "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", "¨", "*", "OK" },
			{ "à", "ä", "ë", "ì", "ï", "ò", "ö", "ü", "\\", "|", "§", "°", "OK" },
			{ "à", "ä", "ë", "ì", "ï", "ò", "ö", "ü", "\\", "|", "§", "°", "OK" },

			{ "q", "s", "d", "f", "g", "h", "j", "k", "l", "m", "ù", "`", "-rowspan-" },
			{ "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", "%", "£", "-rowspan-" },
			{ "á", "â", "ê", "í", "î", "ó", "ô", "ú", "û", "ñ", "¡", "¿", "-rowspan-" },
			{ "á", "â", "ê", "í", "î", "ó", "ô", "ú", "û", "ñ", "¡", "¿", "-rowspan-" },

			{ "<", "w", "x", "c", "v", "b", "n", ",", ";", ":", "=", "ALT", "-colspan-" },
			{ ">", "W", "X", "C", "V", "B", "N", "?", ".", "/", "+", "ALT", "-colspan-" },
			{ "€", "[", "]", "{", "}", "", "", "", "", "", "", "ALT", "-colspan-" },
			{ "€", "[", "]", "{", "}", "", "", "", "", "", "", "ALT", "-colspan-" },

			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" },
			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" },
			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" },
			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" }
		};

		return layout;
	}

	inline const KeyboardLayout& getKrKeyboardLayout()
	{
		static const KeyboardLayout layout = {
			{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "DEL" },
			{ "!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "_", "+", "DEL" },
			{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "DEL" },
			{ "!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "_", "+", "DEL" },

			{ "ㅂ", "ㅈ", "ㄷ", "ㄱ", "ㅅ", "ㅛ", "ㅕ", "ㅑ", "ㅐ", "ㅔ", "[", "]", "OK" },
			{ "ㅃ", "ㅉ", "ㄸ", "ㄲ", "ㅆ", "ㅛ", "ㅕ", "ㅑ", "ㅒ", "ㅖ", "{", "}", "OK" },
			{ "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "[", "]", "OK" },
			{ "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "{", "}", "OK" },

			{ "ㅁ", "ㄴ", "ㅇ", "ㄹ", "ㅎ", "ㅗ", "ㅓ", "ㅏ", "ㅣ", ";", "'", "\\", "-rowspan-" },
			{ "ㅁ", "ㄴ", "ㅇ", "ㄹ", "ㅎ", "ㅗ", "ㅓ", "ㅏ", "ㅣ", ":", "\"", "|", "-rowspan-" },
			{ "a", "s", "d", "f", "g", "h", "j", "k", "l", ";", "'", "\\", "-rowspan-" },
			{ "A", "S", "D", "F", "G", "H", "J", "K", "L", ":", "\"", "|", "-rowspan-" },

			{ "ㅋ", "ㅌ", "ㅊ", "ㅍ", "ㅠ", "ㅜ", "ㅡ", ",", ".", "/", "`", "ALT", "-colspan-" },
			{ "ㅋ", "ㅌ", "ㅊ", "ㅍ", "ㅠ", "ㅜ", "ㅡ", "<", ">", "?", "~", "ALT", "-colspan-" },
			{ "z", "x", "c", "v", "b", "n", "m", ",", ".", "/", "`", "ALT", "-colspan-" },
			{ "Z", "X", "C", "V", "B", "N", "M", "<", ">", "?", "~", "ALT", "-colspan-" },

			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" },
			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" },
			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" },
			{ "SHIFT", "-colspan-", "SPACE", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "-colspan-", "RESET", "-colspan-", "CANCEL", "-colspan-" }
		};

		return layout;
	}

	inline std::string toLower(std::string text)
	{
		for (char& c : text)
			c = c >= 'A' && c <= 'Z' ? c + 32 : c;
		return text;
	}

	inline const KeyboardLayout& getKeyboardLayout(const std::string& language)
	{
		std::string shortName = language;
		auto divider = shortName.find('_');
		if (divider != std::string::npos)
			shortName = toLower(shortName.substr(0, divider));

		if (shortName == "fr")
			return getFrKeyboardLayout();
		if (shortName == "ko")
			return getKrKeyboardLayout();
		return getUsKeyboardLayout();
	}

	inline int columnSpan(const KeyboardLayout& layout, unsigned int group, unsigned int column)
	{
		int span = 1;
		for (unsigned int next = column + 1; next < layout[group * BUTTON_LAYER_SIZE].size(); next++)
		{
			if (std::string(layout[group * BUTTON_LAYER_SIZE][next]) == "-colspan-")
				span++;
			else
				break;
		}
		return span;
	}

	inline int rowSpan(const KeyboardLayout& layout, unsigned int group, unsigned int column)
	{
		int span = 1;
		for (unsigned int row = (group * BUTTON_LAYER_SIZE) + BUTTON_LAYER_SIZE; row < layout.size(); row += BUTTON_LAYER_SIZE)
		{
			if (std::string(layout[row][column]) == "-rowspan-")
				span++;
			else
				break;
		}
		return span;
	}

	struct Button
	{
		std::string key, shiftedKey, altedKey, altedShiftedKey;
		int column, row, columns, rows;
		std::string label;
	};

	struct Keyboard
	{
		std::vector<Button> buttons;   // shift and alt included
		std::string written;           // what the key pressed last did
		bool mMultiLine = false;
		bool mShift = false;
		bool mAlt = false;

		Keyboard(const std::string& language, bool multiLine)
		    : mMultiLine(multiLine)
		{
			const KeyboardLayout& layout = getKeyboardLayout(language);
			for (unsigned int group = 0; group < layout.size() / BUTTON_LAYER_SIZE; group++)
				buildKeyboardRow(layout, group);
		}

		void buildKeyboardRow(const KeyboardLayout& layout, unsigned int group)
		{
			for (unsigned int column = 0; column < layout[group * BUTTON_LAYER_SIZE].size(); column++)
			{
				std::string key = layout[group * BUTTON_LAYER_SIZE][column];
				if (key.empty() || key == "-rowspan-" || key == "-colspan-")
					continue;

				std::string shiftedKey = layout[group * BUTTON_LAYER_SIZE + 1][column];
				std::string altedKey = layout[group * BUTTON_LAYER_SIZE + 2][column];
				std::string altedShiftedKey = layout[group * BUTTON_LAYER_SIZE + 3][column];
				normalizeKeyLabels(key, shiftedKey, altedKey, altedShiftedKey);
				const std::string label = key == "SHIFT" ? "\uF176" : (key == "ALT" ? "\uF141" : key);
				buttons.push_back({ key, shiftedKey, altedKey, altedShiftedKey, (int)column, (int)group, columnSpan(layout, group, column), rowSpan(layout, group, column), label });
			}
		}

		void normalizeKeyLabels(std::string& key, std::string& shiftedKey, std::string& altedKey, std::string& altedShiftedKey) const
		{
			if (key == "DEL")
				key = shiftedKey = altedKey = altedShiftedKey = "\uF177";
			else if (key == "OK")
			{
				key = "\uF058";
				shiftedKey = altedKey = altedShiftedKey = mMultiLine ? "\uF149" : "\uF058";
			}
			else if (key == "SPACE")
			{
				key = " ";
				shiftedKey = " ";
			}
		}

		void updateKeyboardButtons()
		{
			for (auto& kb : buttons)
				if (kb.key != "SHIFT" && kb.key != "ALT")
					kb.label = (mAlt && mShift) ? kb.altedShiftedKey
					    : (mAlt)                ? kb.altedKey
					    : (mShift)              ? kb.shiftedKey
					                            : kb.key;
		}

		void shiftKeys()
		{
			mShift = !mShift;
			updateKeyboardButtons();
		}

		void altKeys()
		{
			if (mShift)
				shiftKeys();
			mAlt = !mAlt;
			updateKeyboardButtons();
		}

		void press(size_t index)
		{
			const Button button = buttons[index];
			const auto& [key, shiftedKey, altedKey, altedShiftedKey, column, row, columns, rows, label] = button;
			written.clear();
			if (key == "SHIFT")
				return shiftKeys();
			if (key == "ALT")
				return altKeys();

			if (key == "\uF058" || key.find("OK") != std::string::npos)
			{
				written = mMultiLine && (mShift || mAlt) ? "\r\n" : "ACCEPT";
				return;
			}
			if (key == "\uF177" || key == "DEL")
			{
				written = "\b";
				return;
			}
			if (key == "SPACE" || key == " ")
			{
				written = " ";
				return;
			}
			if (key == "RESET" || key == "CANCEL")
			{
				written = key;
				return;
			}
			if (mAlt)
			{
				if (mShift && altedShiftedKey.empty())
					return;
				if (altedKey.empty())
					return;
			}

			if (mAlt && mShift)
				written = altedShiftedKey;
			else if (mAlt)
				written = altedKey;
			else if (mShift)
				written = shiftedKey;
			else
				written = key;

			if (es_text_is_korean(Utils::RustText::view(written), true) && mShift)
				shiftKeys();
		}
	};
}   // namespace OldTyping
