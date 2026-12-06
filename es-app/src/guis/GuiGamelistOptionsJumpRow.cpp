#include "guis/GuiGamelistOptions.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "components/TextComponent.h"
#include "utils/StringUtil.h"
#include "views/gamelist/IGameListView.h"

#include <algorithm>
#include <cctype>

void GuiGamelistOptions::addJumpToLetterRow()
{
	if (fromPlaceholder)
		return;

	ComponentListRow row;
	row.elements.clear();

	std::vector<std::string> letters = getGamelist()->getEntriesLetters();
	if (letters.empty())
		return;

	mJumpToLetterList = std::make_shared<LetterList>(mWindow, _("JUMP TO GAME BEGINNING WITH THE LETTER"), false);

	const std::string& cursorName = getGamelist()->getCursor()->getName();
	std::string curChar;

	if (Utils::String::isKorean(cursorName.c_str()))
	{
		const char* koreanLetter = nullptr;

		std::string nameChar = cursorName.substr(0, 3);
		if (!Utils::String::splitHangulSyllable(nameChar.c_str(), &koreanLetter) || !koreanLetter)
			curChar = std::string(letters.at(0));   // Korean supports chosung search only. set default.
		else
			curChar = std::string(koreanLetter, 3);
	}
	else
	{
		curChar = std::string(1, toupper(cursorName[0]));
	}

	if (std::find(letters.begin(), letters.end(), curChar) == letters.end())
		curChar = letters.at(0);

	for (const auto& letter : letters)
		mJumpToLetterList->add(letter, letter, letter == curChar);

	const auto& theme = ThemeData::getMenuTheme();
	row.addElement(std::make_shared<TextComponent>(mWindow, _("JUMP TO GAME BEGINNING WITH THE LETTER"), theme->Text.font, theme->Text.color,
	                   EsLocale::isRTL() ? Alignment::ALIGN_RIGHT : Alignment::ALIGN_LEFT),
	    true);
	row.addElement(mJumpToLetterList, false);
	row.input_handler = [this](InputConfig* config, Input input)
	{
		if (config->isMappedTo(BUTTON_OK, input) && input.value)
		{
			jumpToLetter();
			return true;
		}
		else if (mJumpToLetterList->input(config, input))
		{
			return true;
		}
		return false;
	};
	mMenu.addRow(row);
}
