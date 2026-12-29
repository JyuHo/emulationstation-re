// Loading of a gamelist into the file tree: a game or folder listed in the XML is matched with the
// scanned file, created when the gamelist is trusted or when it sits below the index depth (decided in Rust), and its
// metadata is read. Paths outside the system and unknown extensions are ignored.
#include "Gamelist.h"
#include "GamelistInternal.h"
#include "GamelistRemoteMedia.h"

#include "FileData.h"
#include "FileFilterIndex.h"
#include "Genres.h"
#include "Log.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemData.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "utils/XmlDocument.h"
#include "es_rust_gamelist_load.h"

#include <algorithm>
#include <map>
#include <set>
#include <stack>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	// What the reading in Rust (rust/es-utils/src/gamelist_load.rs) asks and tells about the files of a system
	struct Loading
	{
		SystemData* system;
		std::unordered_map<std::string, FileData*>& fileMap;
		const Utils::Xml::Document* document;
		size_t checkSize;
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

	void load(void* context, FileData* file, uint32_t node, EsText path, bool isFolder) noexcept
	{
		Loading& loading = loadingOf(context);
		MetaDataList& mdl = file->getMetadata();
		const std::map<MetaDataId, std::string> rommMedia = remoteMedia(file);

		mdl.loadFromXML(isFolder ? FOLDER_METADATA : GAME_METADATA, Utils::Xml::Node(loading.document->root().document(), node), loading.system->getStartPath());
		restoreRemoteMedia(mdl, rommMedia);

		// Make sure name gets set if one didn't exist
		if (mdl.getName().empty())
			mdl.set(MetaDataId::Name, file->getDisplayName());

		if (!Settings::ParseGamelistOnly() && !file->getHidden() && Utils::FileSystem::isHidden(text(path)))
			mdl.set(MetaDataId::Hidden, "true");

		Genres::convertGenreToGenreIds(&mdl);

		if (loading.checkSize != SIZE_MAX)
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

	EsGameFiles gameFiles(Loading& loading, const std::string& folder)
	{
		return { &loading, loading.system->getRootFolder(), view(folder), find, add, hasExtension, exists, resolve, load, writeLine };
	}
}   // namespace

FileData* findOrCreateGame(SystemData* system, const std::string& path, std::unordered_map<std::string, FileData*>& fileMap)
{
	Loading loading{ system, fileMap, nullptr, SIZE_MAX, {} };
	const std::string folder = system->getRootFolder()->getPath();
	const EsGameFiles files = gameFiles(loading, folder);
	return es_game_place(&files, view(path));
}

std::vector<FileData*> loadGamelistFile(const std::string xmlpath, SystemData* system, std::unordered_map<std::string, FileData*>& fileMap, size_t checkSize, bool fromFile)   // NOLINT(performance-unnecessary-value-param)
{
	if (fromFile && (Utils::String::toLower(Utils::FileSystem::getExtension(xmlpath)) != ".xml" || !Utils::FileSystem::isRegularFile(xmlpath)))
		return {};

	LOG(LogInfo) << "Parsing XML file \"" << xmlpath << "\"...";

	Utils::Xml::Document doc;
	std::string error;
	if (!(fromFile ? doc.read(xmlpath, error) : doc.parse(xmlpath, error)))
	{
		LOG(LogError) << "Error parsing XML file \"" << xmlpath << "\"!\n	" << error;
		return {};
	}

	Utils::Xml::Node root = doc.root().child("gameList");
	if (!root)
	{
		LOG(LogError) << "Could not find <gameList> node in gamelist \"" << xmlpath << "\"!";
		return {};
	}

	if (checkSize != SIZE_MAX)
	{
		const std::string parentHash = root.attribute("parentHash");
		auto parentSize = es_xml_to_unsigned(Utils::RustText::view(parentHash));
		if (parentSize != checkSize)
		{
			LOG(LogWarning) << "gamelist size don't match !";
			return {};
		}
	}

	const EsGamelistSource source = Settings::ParseGamelistOnly() ? ES_GAMELIST_ALONE : (fromFile ? ES_GAMELIST_DISK : ES_GAMELIST_REQUEST);
	Loading loading{ system, fileMap, &doc, checkSize, {} };
	const std::string folder = system->getRootFolder()->getPath();
	const EsGameFiles files = gameFiles(loading, folder);
	es_gamelist_load(root.document(), root.index(), source, static_cast<size_t>(system->getIndexDirectoryDepth()), &files);
	return loading.loaded;
}
