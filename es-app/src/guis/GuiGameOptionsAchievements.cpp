#include "guis/GuiGameOptions.h"

#include "ApiSystem.h"
#include "LocaleES.h"
#include "es_rust_ui_more.h"
#include "guis/GameActions.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"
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

	const std::string coreList = game->getSourceFileData()->getSystem()->getCompatibleCoreNames(EmulatorFeatures::cheevos);
	const std::string core = game->getCore(true);
	const std::string emulator = game->getEmulator(true);
	std::string msg;
	es_game_achievements_description(false, Utils::RustText::view(core), Utils::RustText::view(emulator), Utils::RustText::view(coreList), &msg,
	    [](void* out, EsRowLabel piece)
	    { static_cast<std::string*>(out)->append(settingsRowText(piece)); });

	mMenu.addWithDescription(_("VIEW THIS GAME'S ACHIEVEMENTS"), msg, nullptr, open, "", false, true);
}
