#include "guis/GuiVersus.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Window.h"
#include "es_rust.h"
#include "guis/GuiMsgBox.h"
#include "utils/StringUtil.h"
#include "views/ViewController.h"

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
