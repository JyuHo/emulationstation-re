#include "guis/GuiGameOptions.h"

#include "ApiSystem.h"
#include "GuiGameAchievements.h"
#include "LocaleES.h"
#include "utils/StringUtil.h"

void GuiGameOptions::setupAchievementsEntry(bool hasCheevos)
{
	FileData* game = mGame;

	if (!hasCheevos)
		return;

	if (!hasCheevos)
		return;

	if (!game->isFeatureSupported(EmulatorFeatures::cheevos))
	{
		std::string coreList = game->getSourceFileData()->getSystem()->getCompatibleCoreNames(EmulatorFeatures::cheevos);
		std::string msg = _U("\uF06A  ");
		msg += _("CURRENT CORE IS NOT COMPATIBLE") + ": " + Utils::String::toUpper(game->getCore(true).empty() ? game->getEmulator(true) : game->getCore(true));
		if (!coreList.empty())
		{
			msg += _U("\r\n\uF05A  ");
			msg += _("COMPATIBLE CORE(S)") + ": " + Utils::String::toUpper(coreList);
		}

		mMenu.addWithDescription(_("VIEW THIS GAME'S ACHIEVEMENTS"), msg, nullptr, [this, game]
		    {
			GuiGameAchievements::show(mWindow, Utils::String::toInteger(game->getMetadata(MetaDataId::CheevosId)));
			close(); }, "", false, true);
	}
	else
	{
		mMenu.addEntry(_("VIEW THIS GAME'S ACHIEVEMENTS"), false, [this, game]
		    {
			GuiGameAchievements::show(mWindow, Utils::String::toInteger(game->getMetadata(MetaDataId::CheevosId)));
			close(); });
	}
}
