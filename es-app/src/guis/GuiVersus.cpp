#include "guis/GuiVersus.h"

#include "FileData.h"
#include "LocaleES.h"
#include "Window.h"
#include "es_rust.h"
#include "es_rust_online_versus.h"
#include "guis/GuiMsgBox.h"
#include "guis/SettingsRow.h"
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
	const EsOnlineScoreInfo info = es_online_versus_score(score.won, score.lost, score.drawn);
	std::string text = settingsRowText(es_online_versus_score_text(info.outcome));
	if (info.played)
	{
		text += "\n\n" + Utils::String::format(_("Matches won: %i").c_str(), static_cast<int>(score.won));
		text += "\n" + Utils::String::format(_("Matches lost: %i").c_str(), static_cast<int>(score.lost));
		if (info.showDraws)
			text += "\n" + Utils::String::format(_("Draws: %i").c_str(), static_cast<int>(score.drawn));
	}
	window->pushGui(new GuiMsgBox(window, match.versus->name + "\n\n" + text, _("OK")));
}
