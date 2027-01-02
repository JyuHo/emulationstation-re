// The games downloaded from RomM, in the lists of ES. Their files are in Rust: rust/es-utils/src/romm_game_files.rs
#include "romm/RommDownloader.h"

#include "CollectionSystemManager.h"
#include "FileData.h"
#include "Gamelist.h"
#include "SystemData.h"
#include "es_rust_romm_game_files.h"
#include "romm/RommHost.h"
#include "romm/RommMedia.h"
#include "scrapers/Scraper.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "views/ViewController.h"
#include "views/gamelist/IGameListView.h"

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	using Progress = std::function<void(int percent, long long bytes)>;

	void follow(void* progress, int32_t percent, int64_t bytes) noexcept
	{
		if (const auto& tell = *static_cast<const Progress*>(progress))
			tell(percent, bytes);
	}

	MetaDataId field(int32_t media)
	{
		return media < 0 ? MetaDataId::Image : Romm::mediaInfo(static_cast<Romm::Media>(media)).metadata;
	}

	void saveAs(void* game, int32_t media, EsText extension, void* out, EsAppend append) noexcept
	{
		const std::string file = Scraper::getSaveAsPath(static_cast<FileData*>(game), field(media), text(extension));
		append(out, reinterpret_cast<const uint8_t*>(file.data()), file.size());
	}

	void keep(void* game, int32_t media, EsText file) noexcept
	{
		static_cast<FileData*>(game)->setMetadata(field(media), text(file));
	}

	// Every list showing the game, including the custom collections bundle the broadcast does not reach
	void refreshGameViews(FileData* source)
	{
		if (ViewController::get() == nullptr)
			return;

		ViewController::get()->onFileChanged(source, FILE_METADATA_CHANGED);

		if (CollectionSystemManager::get() == nullptr)
			return;
		SystemData* bundle = CollectionSystemManager::get()->getCustomCollectionsBundle();
		if (bundle != nullptr && bundle->getRootFolder() != nullptr && bundle->getRootFolder()->FindByPath(source->getPath()) != nullptr)
			if (const auto list = ViewController::get()->getGameListView(bundle, false))
				list->onFileChanged(source, FILE_METADATA_CHANGED);
	}

	// The media fields of files that ES just deleted
	void forgetDeletedMedias(MetaDataList& metadata)
	{
		for (const auto& item : metadata.getMDD())
			if (metadata.getType(item.id) == MetaDataType::MD_PATH && !metadata.get(item.id).empty() && !Utils::FileSystem::exists(metadata.get(item.id), false))
				metadata.set(item.id, "");
	}
}   // namespace

bool Romm::downloadGame(const std::string& path, const Progress& progress, const std::atomic<bool>* cancel, std::string& error)
{
	error.clear();
	return es_romm_game_download(host(), view(path), cancel, const_cast<Progress*>(&progress), follow, &error, append);
}

void Romm::onGameDownloaded(FileData* game, bool refreshViews)
{
	FileData* source = game != nullptr ? game->getSourceFileData() : nullptr;
	if (source == nullptr)
		return;

	source->setRemote(false);
	Utils::FileSystem::FileSystemCache::reset();

	const std::string path = source->getPath();
	es_romm_game_downloaded(host(), view(path));
	es_romm_game_place_medias(host(), view(path), source, saveAs, keep);

	// Persist the RomM metadata in the gamelist, like a scraped game
	source->getMetadata().setDirty();
	saveToGamelistRecovery(source);

	if (CollectionSystemManager::get() != nullptr)
		CollectionSystemManager::get()->refreshCollectionSystems(source);

	if (refreshViews)
		refreshGameViews(source);
}

void Romm::onGameDeleting(FileData* game)
{
	if (game == nullptr || game->getType() != GAME)
		return;

	const std::string path = game->getSourceFileData()->getPath();
	es_romm_game_before_removal(host(), view(path));
}

bool Romm::onGameDeleted(FileData* game)
{
	if (game == nullptr || game->getType() != GAME)
		return false;

	FileData* source = game->getSourceFileData();
	const std::string path = source->getPath();
	if (!es_romm_game_after_removal(host(), view(path)))
		return false;

	forgetDeletedMedias(source->getMetadata());
	source->setRemote(true);
	refreshGameViews(source);
	return true;
}
