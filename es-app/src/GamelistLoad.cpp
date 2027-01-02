// The games of a system for Rust, that reads its gamelist (es-utils/src/gamelist_load.rs): it finds the files of the disk by
// their paths, adds the ones that only the list has, and reads their fields.
#include "Gamelist.h"
#include "GamelistHost.h"
#include "GamelistRemoteMedia.h"

#include "FileData.h"
#include "Genres.h"
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/XmlDocument.h"

#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	struct Loading
	{
		SystemData* system;
		std::unordered_map<std::string, FileData*>& fileMap;
		std::vector<FileData*> loaded;
	};

	Loading& loadingOf(void* context)
	{
		return *static_cast<Loading*>(context);
	}

	EsKnownFile find(void* context, EsText path) noexcept
	{
		const auto& files = loadingOf(context).fileMap;
		const auto it = files.find(text(path));
		return it == files.cend() ? EsKnownFile{} : EsKnownFile{ it->second, it->second->getType() == FOLDER };
	}

	FileData* add(void* context, FileData* folder, EsText path, EsText key, bool isFolder) noexcept
	{
		Loading& loading = loadingOf(context);
		const std::string file = text(path);
		if (!isFolder && loading.system->isArcadeAsset(file))
			return nullptr;

		FileData* item = isFolder ? new FolderData(file, loading.system) : new FileData(GAME, file, loading.system);
		loading.fileMap[text(key)] = item;
		static_cast<FolderData*>(folder)->addChild(item);
		return item;
	}

	bool hasExtension(void* context, EsText extension) noexcept
	{
		return loadingOf(context).system->getSystemEnvData()->isValidExtension(text(extension));
	}

	bool exists(void* /*context*/, EsText path) noexcept
	{
		return Utils::FileSystem::exists(text(path));
	}

	void resolve(void* context, EsText path, void* out, EsAppend append) noexcept
	{
		const std::string whole = Utils::FileSystem::resolveRelativePath(text(path), loadingOf(context).system->getStartPath(), false);
		append(out, view(whole).data, whole.size());
	}

	void load(void* context, FileData* file, const EsFoundGame* found) noexcept
	{
		Loading& loading = loadingOf(context);
		MetaDataList& mdl = file->getMetadata();
		const std::map<MetaDataId, std::string> rommMedia = remoteMedia(file);

		const Utils::Xml::Node node(const_cast<EsXml*>(found->document), found->node);   // it is only read
		mdl.loadFromXML(found->isFolder ? FOLDER_METADATA : GAME_METADATA, node, loading.system->getStartPath());
		restoreRemoteMedia(mdl, rommMedia);

		// Make sure name gets set if one didn't exist
		if (mdl.getName().empty())
			mdl.set(MetaDataId::Name, file->getDisplayName());

		if (!Settings::ParseGamelistOnly() && !file->getHidden() && Utils::FileSystem::isHidden(text(found->path)))
			mdl.set(MetaDataId::Hidden, "true");

		Genres::convertGenreToGenreIds(&mdl);

		if (found->isRecovered)
			mdl.setDirty();
		else
			mdl.resetChangedFlag();

		loading.loaded.push_back(file);
	}

	void writeLine(void* /*context*/, bool isError, EsText line) noexcept
	{
		if (isError)
			LOG(LogError) << text(line);
		else
			LOG(LogWarning) << text(line);
	}

	// The folder is the path of the one of the system
	EsGameFiles gameFiles(Loading& loading, const std::string& folder, bool isRequest)
	{
		const EsGamelistSource source = Settings::ParseGamelistOnly() ? ES_GAMELIST_ALONE : (isRequest ? ES_GAMELIST_REQUEST : ES_GAMELIST_DISK);
		const auto depth = static_cast<size_t>(loading.system->getIndexDirectoryDepth());
		return { &loading, loading.system->getRootFolder(), view(folder), source, depth, find, add, hasExtension, exists, resolve, load, writeLine };
	}
}   // namespace

FileData* findOrCreateGame(SystemData* system, const std::string& path, std::unordered_map<std::string, FileData*>& fileMap)
{
	Loading loading{ system, fileMap, {} };
	const std::string folder = system->getRootFolder()->getPath();
	const EsGameFiles files = gameFiles(loading, folder, true);
	return es_game_place(&files, view(path));
}

void parseGamelist(SystemData* system, std::unordered_map<std::string, FileData*>& fileMap)
{
	Loading loading{ system, fileMap, {} };
	const std::string folder = system->getRootFolder()->getPath();
	const EsGameFiles files = gameFiles(loading, folder, false);
	system->setGamelistHash(es_gamelists_read(Gamelists(system).get(), &files));
}

std::vector<FileData*> receiveGamelist(SystemData* system, const std::string& list, std::unordered_map<std::string, FileData*>& fileMap)
{
	Loading loading{ system, fileMap, {} };
	const std::string folder = system->getRootFolder()->getPath();
	const EsGameFiles files = gameFiles(loading, folder, true);
	es_gamelists_receive(Gamelists(system).get(), view(list), &files);
	return loading.loaded;
}
