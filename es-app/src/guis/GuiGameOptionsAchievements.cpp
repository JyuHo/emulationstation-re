#include "guis/GuiGameOptions.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "guis/GameActions.h"
#include "utils/StringUtil.h"

// The row says when the core of the game does not have the achievements, and the ones that do
void GuiGameOptions::addAchievements()
{
	FileData* game = mGame;
	const auto open = [this]
	{
		GameActions::openAchievements(mWindow, mGame);
		close();
	};

	if (game->isFeatureSupported(EmulatorFeatures::cheevos))
	{
		mMenu.addEntry(_("VIEW THIS GAME'S ACHIEVEMENTS"), false, open);
		return;
	}

	std::string coreList = game->getSourceFileData()->getSystem()->getCompatibleCoreNames(EmulatorFeatures::cheevos);
	std::string msg = _U("\uF06A  ");
	msg += _("CURRENT CORE IS NOT COMPATIBLE") + ": " + Utils::String::toUpper(game->getCore(true).empty() ? game->getEmulator(true) : game->getCore(true));
	if (!coreList.empty())
	{
		msg += _U("\r\n\uF05A  ");
		msg += _("COMPATIBLE CORE(S)") + ": " + Utils::String::toUpper(coreList);
	}

	mMenu.addWithDescription(_("VIEW THIS GAME'S ACHIEVEMENTS"), msg, nullptr, open, "", false, true);
}
