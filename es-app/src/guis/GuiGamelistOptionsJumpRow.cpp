// Row of the options menu of a game list that jumps to a first letter (letters.rs): the choices are
// the letters of the games shown, and the current one is the letter of the selected game.
#include "guis/GuiGamelistOptions.h"

#include "LocaleES.h"
#include "ThemeData.h"
#include "components/TextComponent.h"
#include "utils/RustTexts.h"
#include "es_rust.h"
#include "views/gamelist/IGameListView.h"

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

	const std::string cursorName = getGamelist()->getCursor()->getName();
	const auto views = Utils::RustText::views(letters);
	const int current = es_letters_after({ views.data(), views.size() }, Utils::RustText::view(cursorName), 0);
	const std::string curChar = letters.at(current < 0 ? 0 : current);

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
