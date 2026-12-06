#include "guis/GuiGamelistOptions.h"

#include "ApiSystem.h"
#include "CollectionSystemManager.h"
#include "LocaleES.h"
#include "Settings.h"
#include "views/UIModeController.h"
#include "guis/GuiMenu.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

void GuiGamelistOptions::setupView(bool isInRelevancyMode, FileData* file)
{
	// GameList view style
	mViewMode = std::make_shared<OptionListComponent<std::string>>(mWindow, _("GAMELIST VIEW STYLE"), false);
	std::vector<std::pair<std::string, std::string>> styles;
	styles.push_back(std::pair<std::string, std::string>("automatic", _("automatic")));

	auto mViews = mSystem->getTheme()->getViewsOfTheme();

	bool showViewStyle = mViews.size() > 2;

	for (auto it = mViews.cbegin(); it != mViews.cend(); ++it)
	{
		if (it->first == "basic" || it->first == "detailed" || it->first == "grid")
			styles.push_back(std::pair<std::string, std::string>(it->first, _(it->first.c_str())));
		else
			styles.push_back(*it);
	}

	std::string viewMode = mSystem->getSystemViewMode();

	bool found = false;
	for (auto it = styles.cbegin(); it != styles.cend(); it++)
	{
		bool sel = (viewMode.empty() && it->first == "automatic") || viewMode == it->first;
		if (sel)
			found = true;

		mViewMode->add(it->second, it->first, sel);
	}

	if (!found)
		mViewMode->selectFirstItem();

	if (UIModeController::getInstance()->isUIModeFull())
	{
		if (!isInRelevancyMode)
		{
			mMenu.addGroup(_("VIEW OPTIONS"));

			if (showViewStyle)
				mMenu.addWithLabel(_("GAMELIST VIEW STYLE"), mViewMode);

			mMenu.addEntry(_("VIEW CUSTOMIZATION"), true, [this, system = mSystem]()
			    { GuiMenu::openThemeConfiguration(mWindow, this, nullptr, system->getThemeFolder()); });
		}

		if (file->getType() == FOLDER && ((FolderData*)file)->isVirtualStorage())
			fromPlaceholder = true;
		else if (file->getType() == FOLDER && mSystem->getName() == CollectionSystemManager::get()->getCustomCollectionsBundle()->getName())
			fromPlaceholder = true;

		if (!fromPlaceholder)
		{
			auto srcSystem = file->getSourceFileData()->getSystem();
			auto sysOptions = !mSystem->isGameSystem() || mSystem->isGroupSystem() ? srcSystem : mSystem;

			bool showSystemOptions = ApiSystem::getInstance()->isScriptingSupported(ApiSystem::GAMESETTINGS) && (sysOptions->hasFeatures() || sysOptions->hasEmulatorSelection());
			if (showSystemOptions)
			{
				mMenu.addGroup(_("OPTIONS"));

				if (file && file->hasKeyboardMapping())
				{
					mMenu.addEntry(_("VIEW PAD TO KEYBOARD INFORMATION"), true, [this, file]
					    { GuiMenu::editKeyboardMappings(mWindow, file, false); });
				}
				else if (srcSystem->getKeyboardMapping().isValid())
				{
					mMenu.addEntry(_("VIEW PAD TO KEYBOARD INFORMATION"), true, [this, srcSystem]
					    { GuiMenu::editKeyboardMappings(mWindow, srcSystem, false); });
				}

				mMenu.addEntry(_("ADVANCED SYSTEM OPTIONS"), true, [this, sysOptions]
				    { GuiMenu::popSystemConfigurationGui(mWindow, sysOptions); });
			}
		}
	}
}
