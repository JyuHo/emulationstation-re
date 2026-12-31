#include "guis/GuiGameOptions.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "GuiMetaDataEd.h"
#include "LocaleES.h"
#include "ThreadedHasher.h"
#include "guis/GuiMsgBox.h"
#include "scrapers/Scraper.h"
#include "es_rust_ui_more.h"
#include "scrapers/ThreadedScraper.h"
#include "utils/RustText.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

std::string GuiGameOptions::getCustomCollectionName()
{
	std::string editingSystem = mSystem->getName();

	// need to check if we're editing the collections bundle, as we will want to edit the selected collection within
	if (editingSystem == CollectionSystemManager::get()->getCustomCollectionsBundle()->getName())
	{
		FileData* file = getGamelist()->getCursor();
		// do we have the cursor on a specific collection?
		const bool folder = file->getType() == FOLDER;
		std::string result;
		es_custom_collection_name(Utils::RustText::view(editingSystem), Utils::RustText::view(CollectionSystemManager::get()->getCustomCollectionsBundle()->getName()), folder,
		    Utils::RustText::view(file->getName()), Utils::RustText::view(folder ? "" : file->getSystem()->getName()), &result, Utils::RustText::append);
		return result;
	}
	return editingSystem;
}

void GuiGameOptions::openMetaDataEd()
{
	if (ThreadedScraper::isRunning() || ThreadedHasher::isRunning())
	{
		mWindow->pushGui(new GuiMsgBox(mWindow, _("THIS FUNCTION IS DISABLED WHILE THE SCRAPER IS RUNNING")));
		return;
	}

	// open metadata editor
	// get the FileData that hosts the original metadata
	FileData* file = mGame;
	ScraperSearchParams p;
	p.game = file;
	p.system = file->getSystem();

	std::function<void()> deleteBtnFunc = nullptr;

	if (file->getType() == GAME)
	{
		auto sourceFile = file->getSourceFileData();
		deleteBtnFunc = [sourceFile]
		{ GuiGameOptions::deleteGame(sourceFile); };
	}

	mWindow->pushGui(new GuiMetaDataEd(mWindow, &file->getMetadata(), p, std::bind(&ViewController::onFileChanged, ViewController::get(), file, FILE_METADATA_CHANGED), deleteBtnFunc));

	close();
}
