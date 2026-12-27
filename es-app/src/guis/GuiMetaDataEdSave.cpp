#include "guis/GuiMetaDataEd.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "Gamelist.h"
#include "Genres.h"
#include "LocaleES.h"
#include "MetaDataInternal.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "scrapers/Scraper.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

// As the game keeps it
static std::string kept(MetaDataId id, const std::string& shown)
{
	const EsMetadataHost host = MetaDataDetail::host();
	std::string kept;
	es_metadata_kept(id, Utils::RustText::view(shown), &host, &kept, Utils::RustText::append);
	return kept;
}

void GuiMetaDataEd::save(const std::function<void()>& done)
{
	const std::string root = mMetaData->getRelativeRootPath();
	std::set<std::string> outside;
	for (const Row& row : mRows)
	{
		const std::string value = mMetaData->getType(row.id) == MD_PATH ? kept(row.id, row.value()) : "";
		if (value.empty())
			continue;

		const std::string path = Utils::FileSystem::resolveRelativePath(value, root, true);
		if (path != mMetaData->get(row.id) && !Utils::String::startsWith(path, root))
			outside.insert(value);
	}

	const auto keepAndLeave = [this, done](const std::set<std::string>& filesToCopy)
	{
		keep(filesToCopy);
		done();
	};
	if (outside.empty())
	{
		keepAndLeave({});
		return;
	}

	mWindow->pushGui(new GuiMsgBox(mWindow, _("SOME FILES YOU LINKED ARE LOCATED OUTSIDE THE GAMELIST PATH.\nDO YOU WANT TO USE A COPY OF THESE FILES RELATIVE TO THE GAMELIST ?"), _("YES"), [keepAndLeave, outside]
	    { keepAndLeave(outside); }, _("NO"), [keepAndLeave]
	    { keepAndLeave({}); }, _("CANCEL"), nullptr, ICON_QUESTION));
}

// The path itself if it cannot be copied
static std::string copyOf(FileData* game, MetaDataId id, const std::string& path, const std::string& root)
{
	const std::string source = Utils::FileSystem::resolveRelativePath(path, root, true);
	const std::string copy = Scraper::getSaveAsPath(game, id, Utils::FileSystem::getExtension(source));
	return Utils::FileSystem::copyFile(source, copy) ? copy : path;
}

void GuiMetaDataEd::keep(const std::set<std::string>& filesToCopy)
{
	mScraperParams.system->removeFromIndex(mScraperParams.game);

	for (const Row& row : mRows)
	{
		if (!isChanged(row))
			continue;

		const std::string value = kept(row.id, row.value());
		const bool isCopied = mMetaData->getType(row.id) == MD_PATH && filesToCopy.count(value) > 0;
		if (row.id == MetaDataId::GenreIds)
			mMetaData->set(MetaDataId::Genre, Genres::genreStringFromIds(Utils::String::split(value, ',', true), false));
		mMetaData->set(row.id, isCopied ? copyOf(mScraperParams.game, row.id, value, mMetaData->getRelativeRootPath()) : value);
	}

	mScraperParams.system->addToIndex(mScraperParams.game);
	mScraperParams.game->importP2k(mScrappedPk2);

	if (mSavedCallback)
		mSavedCallback();

	saveToGamelistRecovery(mScraperParams.game);
	CollectionSystemManager::get()->refreshCollectionSystems(mScraperParams.game);
}
