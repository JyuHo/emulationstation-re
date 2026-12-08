#include "guis/GuiMetaDataEd.h"

#include "CollectionSystemManager.h"
#include "components/OptionListComponent.h"
#include "FileData.h"
#include "FileFilterIndex.h"
#include "Gamelist.h"
#include "Genres.h"
#include "LocaleES.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "scrapers/Scraper.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"

#include <set>

bool GuiMetaDataEd::isStatistic(const std::string& name)
{
	for (const auto& in : mMetaDataDecl)
		if (in.key == name && in.isStatistic)
			return true;

	return false;
}

bool GuiMetaDataEd::save()
{
	std::set<std::string> externalFilesToCopy;

	auto performSave = [this](std::set<std::string> filesToCopy)
	{
		// remove game from index
		mScraperParams.system->removeFromIndex(mScraperParams.game);

		for (unsigned int i = 0; i < mEditors.size(); i++)
		{
			std::shared_ptr<GuiComponent> ed = mEditors.at(i);

			auto val = ed->getValue();
			auto key = ed->getTag();

			if (isStatistic(key))
				continue;

			if (key == "genre")
				continue;

			if (key == "genres")
			{
				std::shared_ptr<OptionListComponent<std::string>> list = std::static_pointer_cast<OptionListComponent<std::string>>(ed);
				val = Utils::String::join(list->getSelectedObjects(), ",");

				if (val != mMetaData->get(MetaDataId::GenreIds))
					mMetaData->set("genre", Genres::genreStringFromIds(list->getSelectedObjects(), false));
			}

			if (key == "tags")
			{
				std::shared_ptr<OptionListComponent<std::string>> list = std::static_pointer_cast<OptionListComponent<std::string>>(ed);
				val = Utils::String::join(list->getSelectedObjects(), ",");

				if (val != mMetaData->get(MetaDataId::Tags))
					mMetaData->set("tags", val);
			}

			if (key == "core" || key == "emulator")
			{
				std::shared_ptr<OptionListComponent<std::string>> list = std::static_pointer_cast<OptionListComponent<std::string>>(ed);
				val = list->getSelected();
			}

			if (mMetaData->getType(key) == MD_PATH && !val.empty() && filesToCopy.find(val) != filesToCopy.cend())
			{
				auto rootPath = mMetaData->getRelativeRootPath();
				auto sourceFile = Utils::FileSystem::resolveRelativePath(val, rootPath, true);

				auto destFile = Scraper::getSaveAsPath(mScraperParams.game, mMetaData->getId(key), Utils::FileSystem::getExtension(sourceFile));

				if (Utils::FileSystem::copyFile(sourceFile, destFile))
					val = destFile;
			}

			mMetaData->set(key, val);
		}

		// enter game in index
		mScraperParams.system->addToIndex(mScraperParams.game);
		mScraperParams.game->importP2k(mScrappedPk2);

		if (mSavedCallback)
			mSavedCallback();

		saveToGamelistRecovery(mScraperParams.game);

		// update respective Collection Entries
		CollectionSystemManager::get()->refreshCollectionSystems(mScraperParams.game);
	};

	for (unsigned int i = 0; i < mEditors.size(); i++)
	{
		std::shared_ptr<GuiComponent> ed = mEditors.at(i);
		auto key = ed->getTag();
		if (isStatistic(key))
			continue;

		auto val = ed->getValue();
		if (mMetaData->getType(key) == MD_PATH && !val.empty())
		{
			auto root = mMetaData->getRelativeRootPath();
			auto abs = Utils::FileSystem::resolveRelativePath(val, root, true);

			auto cur = mMetaData->get(key, true);
			if (abs != cur && !Utils::String::startsWith(abs, root))
				externalFilesToCopy.insert(val);
		}
	}

	if (externalFilesToCopy.size())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("SOME FILES YOU LINKED ARE LOCATED OUTSIDE THE GAMELIST PATH.\nDO YOU WANT TO USE A COPY OF THESE FILES RELATIVE TO THE GAMELIST ?"), _("YES"), [this, performSave, externalFilesToCopy]
		    { performSave(externalFilesToCopy); delete this; }, _("NO"), [this, performSave]
		    { performSave(std::set<std::string>()); delete this; }, _("CANCEL"), nullptr, ICON_QUESTION));

		return false;
	}

	performSave(externalFilesToCopy);
	return true;
}
