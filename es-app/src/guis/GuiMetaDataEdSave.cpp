#include "guis/GuiMetaDataEd.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "Gamelist.h"
#include "Genres.h"
#include "LocaleES.h"
#include "MetaDataInternal.h"
#include "es_rust_ui_theme_meta.h"
#include "guis/GuiMetaDataEdSaveRust.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiMsgBox.h"
#include "utils/RustText.h"

// Saving the metadata page: Rust decides which linked files are outside the gamelist and which values are copied or
// converted; C++ keeps the metadata, the files and the dialog.
void GuiMetaDataEd::save(const std::function<void()>& done)
{
	const std::string root = mMetaData->getRelativeRootPath();
	GuiMetaDataSave::Rows rows(mRows.size());
	for (const Row& row : mRows)
	{
		const bool isPath = mMetaData->getType(row.id) == MD_PATH;
		const std::string shown = isPath ? row.value() : "";
		const std::string stored = mMetaData->get(row.id, false);
		const std::string resolved = isPath && !shown.empty() ? mMetaData->get(row.id) : "";
		rows.add(row.id, shown, stored, resolved);
	}

	const EsMetadataHost host = MetaDataDetail::host();
	std::set<std::string> outside;
	es_ui_metadata_outside_files(rows.data(), rows.size(), Utils::RustText::view(root), &host, &outside, [](void* out, EsText value)
	    { static_cast<std::set<std::string>*>(out)->insert(Utils::RustText::text(value)); });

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

void GuiMetaDataEd::keep(const std::set<std::string>& filesToCopy)
{
	mScraperParams.system->removeFromIndex(mScraperParams.game);

	GuiMetaDataSave::Rows rows(mRows.size());
	for (const Row& row : mRows)
		rows.add(row.id, row.value(), mMetaData->get(row.id, false), "");

	std::vector<EsText> copyViews;
	copyViews.reserve(filesToCopy.size());
	for (const auto& file : filesToCopy)
		copyViews.push_back(Utils::RustText::view(file));
	const std::string root = mMetaData->getRelativeRootPath();
	const EsMetadataHost host = MetaDataDetail::host();
	GuiMetaDataSave::KeepTarget target{ mMetaData, mScraperParams.game };
	es_ui_metadata_keep(rows.data(), rows.size(), Utils::RustText::view(root), { copyViews.data(), copyViews.size() }, &host, Genres::names(), &target,
	    GuiMetaDataSave::keepSet, GuiMetaDataSave::keepCopy);

	mScraperParams.system->addToIndex(mScraperParams.game);
	mScraperParams.game->importP2k(mScrappedPk2);

	if (mSavedCallback)
		mSavedCallback();

	saveToGamelistRecovery(mScraperParams.game);
	CollectionSystemManager::get()->refreshCollectionSystems(mScraperParams.game);
}
