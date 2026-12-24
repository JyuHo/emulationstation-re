#include "guis/GuiVersus.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "guis/GuiVersusGame.h"
#include "utils/StringUtil.h"
#include "versus/VersusGames.h"
#include "views/ViewController.h"

GuiVersus::GuiVersus(Window* window)
    : GuiSettings(window, _("VERSUS"))
{
	setSubTitle(_("Arcade fights against a friend or against anybody."));
	addJoin();
	addGames();
}

void GuiVersus::update(int deltaTime)
{
	GuiSettings::update(deltaTime);
	mPlayers.update(deltaTime);
}

void GuiVersus::addJoin()
{
	addEntry(_("JOIN WITH A CODE"), true, [this]
	    {
		    Window* window = mWindow;
		    const auto join = [window](const std::string& typed)
		    { window->postToUiThread([window, typed]
			      { GuiVersusJoin::show(window, typed); }); };
		    const std::string title = _("CODE OF YOUR FRIEND");
		    if (Settings::getInstance()->getBool("UseOSK"))
			    window->pushGui(new GuiTextEditPopupKeyboard(window, title, "", join, false));
		    else
			    window->pushGui(new GuiTextEditPopup(window, title, "", join, false)); });
}

void GuiVersus::addGames()
{
	mMenu.addGroup(_("GAMES"), true);   // even if the theme hides the groups
	for (const auto& versus : VersusGames::load())
	{
		FileData* game = VersusGames::findGame(*versus);
		if (game != nullptr)
		{
			addWithDescription(versus->name, game->getSystem()->getFullName(), mPlayers.add(mWindow, versus), [this, versus, game]
			    { mWindow->pushGui(new GuiVersusGame(mWindow, versus, game)); });
		}
		else
			addWithDescription(versus->name, _("YOU DO NOT HAVE THIS GAME") + ": " + versus->games().front(), nullptr);
	}
}

void GuiVersus::showError(Window* window, const std::string& message)
{
	window->pushGui(new GuiMsgBox(window, message, _("OK"), nullptr, GuiMsgBoxIcon::ICON_ERROR));
}

void GuiVersus::play(Window* window, FileData* game, const std::shared_ptr<const VersusMatch>& match)
{
	LaunchGameOptions options;
	options.versus = match;
	options.versionSelected = true;

	// once this page is no longer being updated
	window->postToUiThread([window, game, options]
	    {
		    while (window->peekGui() != nullptr && window->peekGui() != ViewController::get())
			    delete window->peekGui();
		    ViewController::get()->launch(game, options); });
}

void GuiVersus::showScore(Window* window, const VersusMatch& match, const EsVersusScore& score)
{
	std::string text = _("No match was played until its end.");
	if (score.won + score.lost + score.drawn > 0)
	{
		text = score.won > score.lost ? _("YOU WIN!") : (score.won < score.lost ? _("YOU LOSE") : _("DRAW"));
		text += "\n\n" + Utils::String::format(_("Matches won: %i").c_str(), static_cast<int>(score.won));
		text += "\n" + Utils::String::format(_("Matches lost: %i").c_str(), static_cast<int>(score.lost));
		if (score.drawn > 0)
			text += "\n" + Utils::String::format(_("Draws: %i").c_str(), static_cast<int>(score.drawn));
	}
	window->pushGui(new GuiMsgBox(window, match.versus->name + "\n\n" + text, _("OK")));
}
