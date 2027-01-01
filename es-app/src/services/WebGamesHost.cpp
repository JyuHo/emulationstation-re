// The bridge between the web server pages and the rules of Rust (web_games.rs).
#include "services/WebGamesHost.h"

#include "FileData.h"
#include "SystemData.h"
#include "utils/RustText.h"

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append) noexcept
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void treeChildren(void*, void* folder, void* out, EsWebObjectAdd add) noexcept
	{
		const auto* data = static_cast<FolderData*>(folder);
		if (data == nullptr)
			return;

		for (FileData* child : data->getChildren())
			add(out, child);
	}

	bool treeIsFolder(void*, void* file) noexcept
	{
		const auto* data = static_cast<FileData*>(file);
		return data != nullptr && data->getType() == FOLDER;
	}

	void treePath(void*, void* file, void* out, EsAppend append) noexcept
	{
		const auto* data = static_cast<FileData*>(file);
		if (data == nullptr)
			return;

		appendText(data->getPath(), out, append);
	}

	void searchSystems(void*, void* out, EsWebObjectAdd add) noexcept
	{
		for (SystemData* system : SystemData::sSystemVector)
			if (system != nullptr)
				add(out, system);
	}

	bool searchIsCollection(void*, void* system) noexcept
	{
		auto* data = static_cast<SystemData*>(system);
		return data != nullptr && data->isCollection();
	}

	bool searchIsGameSystem(void*, void* system) noexcept
	{
		auto* data = static_cast<SystemData*>(system);
		return data != nullptr && data->isGameSystem();
	}

	void searchGames(void*, void* system, void* out, EsWebObjectAdd add) noexcept
	{
		const auto* data = static_cast<SystemData*>(system);
		if (data == nullptr || data->getRootFolder() == nullptr)
			return;

		for (FileData* file : data->getRootFolder()->getFilesRecursive(GAME))
			if (file != nullptr)
				add(out, file);
	}

	void searchPath(void*, void* game, void* out, EsAppend append) noexcept
	{
		const auto* data = static_cast<FileData*>(game);
		if (data != nullptr)
			appendText(data->getPath(), out, append);
	}

	void searchFullPath(void*, void* game, void* out, EsAppend append) noexcept
	{
		auto* data = static_cast<FileData*>(game);
		if (data != nullptr)
			appendText(data->getFullPath(), out, append);
	}

	size_t collectionCount(void*) noexcept
	{
		return SystemData::sSystemVector.size();
	}

	void* collectionAt(void*, size_t place) noexcept
	{
		return place < SystemData::sSystemVector.size() ? static_cast<void*>(SystemData::sSystemVector[place]) : nullptr;
	}

	bool collectionIsCollection(void*, void* system) noexcept
	{
		auto* data = static_cast<SystemData*>(system);
		return data != nullptr && data->isCollection();
	}

	bool collectionHasPath(void*, void* system, EsText path) noexcept
	{
		const auto* data = static_cast<SystemData*>(system);
		const FolderData* root = data != nullptr ? data->getRootFolder() : nullptr;
		return root != nullptr && root->FindByPath(Utils::RustText::text(path)) != nullptr;
	}

	void addCollection(void* out, void* collection) noexcept
	{
		static_cast<std::vector<SystemData*>*>(out)->push_back(static_cast<SystemData*>(collection));
	}
}   // namespace

EsWebGameTreeHost webGameTreeHost()
{
	return { nullptr, treeChildren, treeIsFolder, treePath };
}

FileData* webFindGameByPath(const std::string& path)
{
	const EsWebGameSearchHost host = { nullptr, searchSystems, searchIsCollection, searchIsGameSystem, searchGames, searchPath, searchFullPath };
	return static_cast<FileData*>(es_web_find_game_by_path(&host, Utils::RustText::view(path)));
}

std::vector<SystemData*> webCollectionsWithPath(const std::string& path)
{
	std::vector<SystemData*> collections;
	const EsWebCollectionsHost host = { nullptr, collectionCount, collectionAt, collectionIsCollection, collectionHasPath };
	es_web_collections_with_path(&host, Utils::RustText::view(path), &collections, addCollection);
	return collections;
}
