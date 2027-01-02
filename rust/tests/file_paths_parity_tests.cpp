// Asks the Rust code and the C++ code that it replaced the paths and names of the same made-up
// files, folders and systems, then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_library.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace old_file_paths
{
	// FileType of FileData.h
	enum FileType : uint8_t
	{
		GAME = 1,
		FOLDER = 2,
		PLACEHOLDER = 3
	};

	// The platform identifiers that getDisplayName tests
	namespace PlatformIds
	{
		enum PlatformId : uint8_t
		{
			ARCADE,
			NEOGEO
		};
	}   // namespace PlatformIds

	// What MameNames::getInstance()->getRealName does in the test
	struct MameNames
	{
		static MameNames* getInstance()
		{
			static MameNames instance;
			return &instance;
		}

		std::string getRealName(const std::string& _mameName) const
		{
			const auto name = names.find(_mameName);
			return name != names.cend() ? name->second : _mameName;
		}

		const std::map<std::string, std::string> names = { { "sf2", "Street Fighter II" }, { "mslug", "Metal Slug" }, { "a", "The first" } };
	};

	// Utils::FileSystem::getFileName of the C++ code before it moved to Rust
	inline std::string fileName(const std::string& _path)
	{
		for (int i = static_cast<int>(_path.size()) - 1; i > 0; i--)
			if (_path[i] == '/' || _path[i] == '\\')
				return _path.substr(i + 1);

		return _path;
	}

	// Utils::FileSystem::getStem of the C++ code before it moved to Rust
	inline std::string stem(const std::string& _path)
	{
		int lastPathSplit = 0;
		int extPos = -1;

		const char* p = _path.c_str();
		for (int i = static_cast<int>(_path.size()) - 1; i >= 0; i--)
		{
			if (extPos < 0 && p[i] == '.')
				extPos = i;

			if (p[i] == '/' || p[i] == '\\')
			{
				lastPathSplit = i + 1;
				break;
			}
		}

		if (extPos < 0)
		{
			if (lastPathSplit == 0)
				return _path;

			return _path.substr(lastPathSplit);
		}

		return _path.substr(lastPathSplit, extPos - lastPathSplit);
	}

	// Utils::String::replace of the C++ code
	inline std::string replace(const std::string& _string, const std::string& _replace, const std::string& _with)
	{
		if (_replace.empty())
			return _string;

		std::string string = _string;

		size_t pos = 0;
		while ((pos = string.find(_replace, pos)) != std::string::npos)
		{
			string = string.replace(pos, _replace.length(), _with.c_str());
			pos += _with.length();
		}

		return string;
	}

	// Utils::String::join of the C++ code
	inline std::string join(const std::vector<std::string>& items, const std::string& separator)
	{
		std::string data;

		for (const auto& line : items)
		{
			if (!data.empty())
				data += separator;

			data += line;
		}

		return data;
	}

	// FileData::getPath as it was before the port
	template <typename File>
	std::string getPath(File* file)
	{
		const std::string path = file->getOwnPath();
		return path.empty() ? file->getSystemEnvData()->mStartPath : path;
	}

	// FileData::getDisplayName as it was before the port (without the cache, which holds the same value)
	template <typename File>
	std::string getDisplayName(File* file)
	{
		std::string stem = old_file_paths::stem(getPath(file));
		if (file->getSystem() && (file->getSystem()->hasPlatformId(PlatformIds::ARCADE) || file->getSystem()->hasPlatformId(PlatformIds::NEOGEO)))
			stem = MameNames::getInstance()->getRealName(stem);

		return stem;
	}

	// FileData::getBreadCrumbPath as it was before the port. The custom collections bundle name is
	// the one of the model (CollectionSystemManager::get()->getCustomCollectionsBundle()->getName()).
	template <typename File>
	std::string getBreadCrumbPath(File* file, const std::string& collectionBundleName)
	{
		std::vector<std::string> paths;

		File* root = file->getSystem()->getParentGroupSystem() != nullptr ? file->getSystem()->getParentGroupSystem()->getRootFolder() : file->getSystem()->getRootFolder();

		File* parent = (file->getType() == GAME ? file->getParent() : file);
		parent = (file->getType() == GAME ? file->getParent() : file);
		while (parent != nullptr)
		{
			if (parent == root->getSystem()->getRootFolder() && !parent->getSystem()->isCollection())
				break;

			if (parent->getSystem()->getName() == collectionBundleName)
				break;

			if (parent->getSystem()->isGroupChildSystem() &&
			    parent->getSystem()->getParentGroupSystem() != nullptr &&
			    parent->getParent() == parent->getSystem()->getParentGroupSystem()->getRootFolder() &&
			    parent->getSystem()->getName() != "windows_installers")
				break;

			paths.push_back(parent->getName());
			parent = parent->getParent();
		}

		std::reverse(paths.begin(), paths.end());
		return join(paths, " > ");
	}

	// FileData::getConfigurationName as it was before the port
	template <typename File>
	std::string getConfigurationName(File* file)
	{
		std::string gameConf = fileName(getPath(file));
		gameConf = replace(gameConf, "=", "");
		gameConf = replace(gameConf, "#", "");
		gameConf = file->getSourceFileData()->getSystem()->getName() + std::string("[\"") + gameConf + std::string("\"]");
		return gameConf;
	}

	// FileData::getName as it was before the port
	template <typename File>
	std::string getName(File* file)
	{
		if (file->getSystem() != nullptr && file->getSystem()->getShowFilenames())
			return file->getDisplayName();

		return file->getMetadataName();
	}
}   // namespace old_file_paths

namespace
{
	struct FakeModel;
	struct FakeFile;

	struct FakeEnvironment
	{
		std::string mStartPath;
	};

	struct FakeSystem
	{
		FakeModel* model = nullptr;
		std::string name;
		bool collection = false;
		bool groupChild = false;
		bool showFilenames = false;
		bool arcade = false;
		bool neogeo = false;
		FakeSystem* parentGroup = nullptr;
		FakeFile* root = nullptr;
		FakeEnvironment env;
		uint32_t id = 0;

		const std::string& getName() const
		{
			return name;
		}
		bool isCollection() const
		{
			return collection;
		}
		bool isGroupChildSystem() const
		{
			return groupChild;
		}
		FakeSystem* getParentGroupSystem() const
		{
			return parentGroup;
		}
		FakeFile* getRootFolder() const
		{
			return root;
		}
		bool getShowFilenames() const
		{
			return showFilenames;
		}
		bool hasPlatformId(old_file_paths::PlatformIds::PlatformId id) const
		{
			return id == old_file_paths::PlatformIds::ARCADE ? arcade : neogeo;
		}
	};

	struct FakeFile
	{
		FakeModel* model = nullptr;
		old_file_paths::FileType type = old_file_paths::GAME;
		FakeFile* parent = nullptr;
		FakeSystem* system = nullptr;
		FakeFile* source = nullptr;
		bool collectionProxy = false;

		std::string name;
		std::string ownPath;
		std::string metadataName;
		std::string cachedDisplayName;
		bool hasDisplayName = false;
		EsTreeId node{};

		old_file_paths::FileType getType() const
		{
			return type;
		}
		FakeFile* getParent() const
		{
			return parent;
		}
		FakeSystem* getSystem() const
		{
			return system;
		}
		FakeFile* getSourceFileData() const
		{
			return source != nullptr ? source : const_cast<FakeFile*>(this);
		}
		FakeEnvironment* getSystemEnvData() const;
		std::string getOwnPath() const
		{
			return collectionProxy && source != nullptr ? source->ownPath : ownPath;
		}
		std::string getPath() const;
		std::string getMetadataName() const
		{
			return metadataName;
		}
		std::string getName() const;
		std::string& getDisplayName();
	};

	struct FakeModel
	{
		std::vector<std::unique_ptr<FakeSystem>> systems;
		std::vector<std::unique_ptr<FakeFile>> files;
		std::string collectionBundleName;
	};

	FakeEnvironment* FakeFile::getSystemEnvData() const
	{
		if (collectionProxy && source != nullptr)
			return source->getSystemEnvData();

		return &system->env;
	}

	std::string FakeFile::getPath() const
	{
		return old_file_paths::getPath(const_cast<FakeFile*>(this));
	}

	std::string FakeFile::getName() const
	{
		if (collectionProxy && source != nullptr)
			return source->getName();

		return old_file_paths::getName(const_cast<FakeFile*>(this));
	}

	std::string& FakeFile::getDisplayName()
	{
		if (collectionProxy && source != nullptr)
			return source->getDisplayName();

		if (!hasDisplayName)
		{
			cachedDisplayName = old_file_paths::getDisplayName(this);
			hasDisplayName = true;
		}

		return cachedDisplayName;
	}

	std::mt19937_64 generator(20270101);   // always the same data, so a failure can be reproduced
	size_t failures = 0;
	size_t comparisons = 0;

	size_t below(size_t count)
	{
		return generator() % count;
	}

	const std::vector<std::string>& pieces()
	{
		static const std::vector<std::string> values = {
			"",
			"a",
			"Game",
			" ",
			"(",
			")",
			"[",
			"]",
			"!",
			"_",
			".",
			"/",
			"\\",
			"..",
			"é",
			"ドラゴン",
			"\xFF",
			"\xC3\x28",
			"\x80\xFF",
			std::string("a\0b", 3),
			"foo=bar#baz",
			"=",
			"#",
			"windows_installers",
			"custom-bundle",
			"root",
			"folder",
			"C:",
			"snes",
			"arcade",
		};
		return values;
	}

	std::string pick(const std::vector<std::string>& from)
	{
		return from[below(from.size())];
	}

	std::string randomText(size_t most = 4)
	{
		const auto& from = pieces();
		std::string value;
		for (size_t count = below(most + 1); count > 0; --count)
			value += pick(from);
		return value;
	}

	std::string randomPath()
	{
		static const std::vector<std::string> special = {
			"/roms/snes/a=b#c.zip",
			"C:\\games\\a=b#c.sfc",
			"a=b#c",
			"",
			"/",
			"\\",
			"///",
			"a//b=c#d",
			std::string("x=y#z\0tail", 10),
			"/a\\b/c=d#e",
		};
		if (below(4) == 0)
			return special[below(special.size())];

		static const std::vector<std::string> starts = { "", "/", "\\", "/roms/", "C:\\roms\\", "//net/", "/été/", "/\xFF/", "./", "../" };
		std::string value = pick(starts);
		for (size_t count = below(5); count > 0; --count)
			value += pick(pieces());
		return value;
	}

	FakeSystem* addSystem(FakeModel& model, const std::string& name, const std::string& startPath)
	{
		model.systems.push_back(std::make_unique<FakeSystem>());
		FakeSystem* system = model.systems.back().get();
		system->model = &model;
		system->name = name;
		system->env.mStartPath = startPath;
		return system;
	}

	FakeFile* addFile(FakeModel& model)
	{
		model.files.push_back(std::make_unique<FakeFile>());
		FakeFile* file = model.files.back().get();
		file->model = &model;
		return file;
	}

	FakeFile* addRoot(FakeModel& model, FakeSystem* system, const std::string& name)
	{
		FakeFile* root = addFile(model);
		root->type = old_file_paths::FOLDER;
		root->system = system;
		root->name = name;
		root->ownPath = randomPath();
		root->metadataName = randomText();
		system->root = root;
		return root;
	}

	void give(const std::string& value, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	// A model in the library, as ES puts its systems and its games there
	class Shown
	{
	  public:
		explicit Shown(FakeModel& model)
		{
			sBundleName = &model.collectionBundleName;
			for (const auto& system : model.systems)
			{
				const EsNewSystem added{ asValue(system.get()), Utils::RustText::view(system->name), Utils::RustText::view(system->env.mStartPath), {}, system->arcade || system->neogeo, false, system->collection };
				system->id = es_library_add_system(&added);
			}
			for (const auto& file : model.files)
				add(*file);
			for (const auto& file : model.files)
				if (file->parent != nullptr)
					es_tree_add_child(file->parent->node, file->node, true);
			for (const auto& system : model.systems)
				if (system->root != nullptr)
					es_library_set_root(system->id, system->root->node);
			mModel = &model;
		}

		~Shown()
		{
			for (const auto& file : mModel->files)
				es_tree_remove(file->node);
			for (const auto& system : mModel->systems)
				es_library_remove_system(system->id);
		}
		Shown(const Shown&) = delete;
		Shown& operator=(const Shown&) = delete;

		static EsLibraryHost host()
		{
			const EsMetadataHost fields{ Utils::RustText::view(""), nullptr, nullptr, nullptr, nullptr };   // no name is a path
			return { fields, group, isInGroup, showsFileNames, collectionsName, [] {}, false, nullptr, nullptr, nullptr, nullptr, nullptr };
		}

	  private:
		static SystemData* asValue(FakeSystem* system)
		{
			return reinterpret_cast<SystemData*>(system);
		}
		static const FakeSystem* systemOf(SystemData* value)
		{
			return reinterpret_cast<const FakeSystem*>(value);
		}

		static uint32_t group(SystemData* system)
		{
			const FakeSystem* parent = systemOf(system)->parentGroup;
			return parent != nullptr ? parent->id : 0;
		}
		static bool isInGroup(SystemData* system)
		{
			return systemOf(system)->groupChild;
		}
		static bool showsFileNames(SystemData* system)
		{
			return systemOf(system)->showFilenames;
		}
		static void collectionsName(void* out, EsAppend append)
		{
			give(*sBundleName, out, append);
		}

		// The source of an entry is always before it
		static void add(FakeFile& file)
		{
			const bool isProxy = file.collectionProxy && file.source != nullptr;
			EsMetadata* fields = es_metadata_new();
			es_metadata_set(fields, 0, Utils::RustText::view(file.metadataName), {});
			const EsTreeEntry entry{ reinterpret_cast<FileData*>(&file), Utils::RustText::view(file.ownPath), isProxy ? &file.source->node : nullptr, isProxy ? nullptr : fields, file.system->id, static_cast<uint8_t>(file.type), false, false };
			file.node = es_tree_add(&entry);
			es_metadata_close(fields);
		}

		static inline const std::string* sBundleName = nullptr;
		FakeModel* mModel = nullptr;
	};

	void generateModel(FakeModel& model)
	{
		model.collectionBundleName = below(4) == 0 ? std::string() : randomText(3);
		if (below(4) == 0)
			model.collectionBundleName = "custom-bundle";

		const size_t systemCount = 1 + below(5);
		for (size_t i = 0; i < systemCount; i++)
		{
			const size_t naming = below(8);
			const std::string name = naming == 0 ? "windows_installers" : naming == 1 ? model.collectionBundleName
			                                                                          : randomText(3);
			FakeSystem* system = addSystem(model, name, randomPath());
			system->collection = below(3) == 0;
			system->groupChild = below(3) == 0;
			system->showFilenames = below(2) == 0;
			system->arcade = below(5) == 0;
			system->neogeo = below(5) == 0;
			addRoot(model, system, randomText());
		}

		// Sometimes a root belongs to another system, so the first stop test reads root->getSystem().
		if (systemCount > 1 && below(4) == 0)
			model.files[0]->system = model.systems[below(systemCount)].get();

		for (auto& systemPtr : model.systems)
		{
			const size_t choice = below(5);
			if (choice == 0)
				systemPtr->parentGroup = nullptr;
			else if (choice == 1)
				systemPtr->parentGroup = systemPtr.get();
			else
				systemPtr->parentGroup = model.systems[below(systemCount)].get();
		}

		if (below(2) == 0)
		{
			FakeSystem* group = model.systems[below(systemCount)].get();
			FakeSystem* child = model.systems[below(systemCount)].get();
			child->groupChild = true;
			child->parentGroup = group;
			child->name = below(2) == 0 ? "windows_installers" : randomText(2);
			FakeFile* folder = addFile(model);
			folder->type = old_file_paths::FOLDER;
			folder->parent = group->root;
			folder->system = child;
			folder->name = randomText();
			folder->ownPath = randomPath();
			folder->metadataName = randomText();
		}

		if (below(2) == 0)
			model.systems[below(systemCount)]->name = model.collectionBundleName;

		const size_t rootCount = systemCount;
		std::vector<FakeFile*> folders;
		for (size_t i = 0; i < rootCount; i++)
			folders.push_back(model.files[i].get());

		const size_t fileCount = 8 + below(18);
		for (size_t i = 0; i < fileCount; i++)
		{
			FakeFile* file = addFile(model);
			const size_t kind = below(12);
			file->type = kind < 6 ? old_file_paths::GAME : kind < 10 ? old_file_paths::FOLDER
			                                                         : old_file_paths::PLACEHOLDER;
			file->parent = folders[below(folders.size())];
			file->system = below(3) == 0 ? model.systems[below(systemCount)].get() : file->parent->system;
			if (file->system == nullptr)
				file->system = model.systems[below(systemCount)].get();
			file->name = randomText();
			file->ownPath = below(4) == 0 ? std::string() : randomPath();
			file->metadataName = randomText();
			if (file->type == old_file_paths::FOLDER)
				folders.push_back(file);
		}

		std::vector<FakeFile*> nonProxies;
		for (size_t i = 0; i < rootCount; i++)
			nonProxies.push_back(model.files[i].get());
		for (size_t i = rootCount; i < model.files.size(); i++)
		{
			FakeFile* file = model.files[i].get();
			if (below(3) == 0)
			{
				file->collectionProxy = true;
				file->source = nonProxies[below(nonProxies.size())];
				if (below(2) == 0)
					file->ownPath.clear();
			}
			else
				nonProxies.push_back(file);
		}
	}

	std::string escape(const std::string& value)
	{
		std::string out;
		static const char hex[] = "0123456789ABCDEF";
		for (unsigned char byte : value)
		{
			if (byte >= 32 && byte < 127 && byte != '\\')
				out += static_cast<char>(byte);
			else
			{
				out += "\\x";
				out += hex[byte >> 4];
				out += hex[byte & 15];
			}
		}
		return out;
	}

	void fail(const char* what, size_t fileId, const std::string& rust, const std::string& old)
	{
		if (++failures <= 20)
			std::fprintf(stderr, "%s: file %zu rust=\"%s\" old=\"%s\"\n", what, fileId, escape(rust).c_str(), escape(old).c_str());
	}

	void compareText(const char* what, size_t fileId, const std::string& rust, const std::string& old)
	{
		++comparisons;
		if (rust != old)
			fail(what, fileId, rust, old);
	}

	std::string textOf(const FakeFile* file, EsGameText what)
	{
		std::string text;
		const EsLibraryHost host = Shown::host();
		es_game_text(&host, file->node, what, &text, Utils::RustText::append);
		return text;
	}

	void compareFile(FakeModel& model, FakeFile* file, size_t fileId)
	{
		compareText("breadcrumb", fileId, textOf(file, ES_GAME_BREADCRUMB), old_file_paths::getBreadCrumbPath(file, model.collectionBundleName));
		compareText("configurationName", fileId, textOf(file, ES_GAME_CONFIGURATION), old_file_paths::getConfigurationName(file));
		compareText("path", fileId, textOf(file, ES_GAME_PATH), old_file_paths::getPath(file));
		compareText("displayName", fileId, textOf(file, ES_GAME_DISPLAY_NAME), file->getDisplayName());
		compareText("name", fileId, textOf(file, ES_GAME_NAME), file->getName());
	}

	void runModel(FakeModel& model, size_t& fileCount)
	{
		const Shown shown(model);
		for (size_t i = 0; i < model.files.size(); i++)
			compareFile(model, model.files[i].get(), i);
		fileCount += model.files.size();
	}

	void runEdgeCases(size_t& fileCount)
	{
		FakeModel model;
		model.collectionBundleName = "custom-bundle";

		FakeSystem* snes = addSystem(model, "snes", "/roms/snes");
		FakeSystem* arcade = addSystem(model, "arcade", "/roms/arcade");
		arcade->arcade = true;
		FakeSystem* neogeo = addSystem(model, "neogeo", "/roms/neo");
		neogeo->neogeo = true;
		FakeSystem* col = addSystem(model, "favorites", "/data/favorites");
		col->collection = true;
		FakeSystem* bundle = addSystem(model, "custom-bundle", "/data/custom");
		FakeSystem* group = addSystem(model, "group", "/roms/group");
		FakeSystem* child = addSystem(model, "child", "/roms/child");
		child->groupChild = true;
		child->parentGroup = group;
		FakeSystem* win = addSystem(model, "windows_installers", "/roms/win");
		win->groupChild = true;
		win->parentGroup = group;

		FakeFile* snesRoot = addRoot(model, snes, "snes-root");
		FakeFile* arcadeRoot = addRoot(model, arcade, "arcade-root");
		FakeFile* neoRoot = addRoot(model, neogeo, "neo-root");
		FakeFile* colRoot = addRoot(model, col, "favorites-root");
		addRoot(model, bundle, "bundle-root");
		FakeFile* groupRoot = addRoot(model, group, "group-root");
		addRoot(model, child, "child-root");
		FakeFile* winRoot = addRoot(model, win, "win-root");
		(void)snesRoot;
		(void)arcadeRoot;
		(void)neoRoot;
		(void)winRoot;

		auto folder = [&](FakeFile* parent, FakeSystem* system, const std::string& name) -> FakeFile*
		{
			FakeFile* file = addFile(model);
			file->type = old_file_paths::FOLDER;
			file->parent = parent;
			file->system = system;
			file->name = name;
			file->ownPath = randomPath();
			file->metadataName = name;
			return file;
		};
		auto game = [&](FakeFile* parent, FakeSystem* system, const std::string& name) -> FakeFile*
		{
			FakeFile* file = addFile(model);
			file->type = old_file_paths::GAME;
			file->parent = parent;
			file->system = system;
			file->name = name;
			file->ownPath = randomPath();
			file->metadataName = "Meta:" + name;
			return file;
		};

		FakeFile* games = folder(snesRoot, snes, "Games");
		FakeFile* snesFolder = folder(games, snes, "SNES");
		FakeFile* gameFile = game(snesFolder, snes, "Game=a#b.sfc");
		gameFile->ownPath = "/roms/snes/a=b#c\0d.sfc";
		FakeFile* emptyName = folder(snesFolder, snes, "");
		FakeFile* oddName = folder(emptyName, snes, std::string("a\0b\xff", 4));
		game(oddName, snes, std::string("x\0y", 3));

		folder(colRoot, col, "CollectionFolder");
		FakeFile* bundleFolder = folder(snesRoot, bundle, "BundleFolder");
		folder(bundleFolder, snes, "BelowBundle");

		folder(groupRoot, child, "GroupChildFolder");
		FakeFile* winFolder = folder(groupRoot, win, "WinFolder");
		game(winFolder, win, "WinGame");

		FakeFile* arcadeGame = game(arcadeRoot, arcade, "sf2.zip");
		arcadeGame->ownPath = "/roms/arcade/sf2.zip";
		FakeFile* crossSource = game(snesRoot, snes, "cross");
		crossSource->collectionProxy = true;
		crossSource->source = arcadeGame;
		crossSource->ownPath = "/roms/snes/cross=a#b.sfc";
		FakeFile* neoGame = game(neoRoot, neogeo, "mslug.zip");
		neoGame->ownPath = "/roms/neo/mslug.zip";

		snes->showFilenames = true;
		FakeFile* shown = game(snesFolder, snes, "shown");
		shown->ownPath = "";
		shown->metadataName = "meta";
		FakeFile* source = game(snesFolder, snes, "source");
		source->ownPath = "/roms/snes/source.zip";
		FakeFile* collectionEntry = game(snesFolder, snes, "entry");
		collectionEntry->collectionProxy = true;
		collectionEntry->source = source;
		collectionEntry->ownPath = "";

		const std::vector<std::string> paths = {
			"/roms/snes/a=b#c.zip",
			"C:\\games\\a=b#c.sfc",
			"/a",
			"/",
			"",
			std::string("/roms/x=y#z\0tail", 16),
			"a=b#c",
		};
		for (const std::string& path : paths)
		{
			FakeFile* file = game(snesRoot, snes, "path");
			file->ownPath = path;
		}

		runModel(model, fileCount);
	}

	void runDeepChain(size_t& fileCount)
	{
		FakeModel model;
		model.collectionBundleName = "bundle";
		FakeSystem* system = addSystem(model, "deep", "/deep");
		FakeFile* root = addRoot(model, system, "root");
		FakeFile* parent = root;
		constexpr size_t DEPTH = 1500;
		for (size_t i = 0; i < DEPTH; i++)
		{
			FakeFile* folder = addFile(model);
			folder->type = old_file_paths::FOLDER;
			folder->parent = parent;
			folder->system = system;
			folder->name = i % 97 == 0 ? std::string("n\0", 2) : "level" + std::to_string(i);
			folder->ownPath = i % 101 == 0 ? std::string() : "/deep/f" + std::to_string(i);
			folder->metadataName = "meta" + std::to_string(i);
			parent = folder;
		}
		FakeFile* gameFile = addFile(model);
		gameFile->type = old_file_paths::GAME;
		gameFile->parent = parent;
		gameFile->system = system;
		gameFile->name = "last";
		gameFile->ownPath = "/deep/last=a#b.sfc";
		gameFile->metadataName = "last meta";
		runModel(model, fileCount);
	}
}   // namespace

int main()
{
	const auto names = std::filesystem::temp_directory_path() / ("es-file-paths-" + std::to_string(std::random_device()()) + ".xml");
	std::ofstream file(names);
	file << "<roms>";
	for (const auto& [id, name] : old_file_paths::MameNames::getInstance()->names)
		file << "<rom id=\"" << id << "\" name=\"" << name << "\"/>";
	file << "</roms>";
	file.close();
	const std::string namesPath = names.string();
	EsArcade* arcade = es_arcade_open(Utils::RustText::view(namesPath), {}, nullptr, [](void*, EsText, EsText)
	    { ++failures; });
	es_arcade_share(arcade);
	std::filesystem::remove(names);

	constexpr size_t ROUNDS = 400;
	size_t fileCount = 0;
	for (size_t round = 0; round < ROUNDS; round++)
	{
		FakeModel model;
		generateModel(model);
		runModel(model, fileCount);
	}
	runEdgeCases(fileCount);
	runDeepChain(fileCount);

	es_arcade_share(nullptr);
	es_arcade_close(arcade);

	std::printf("%zu made-up files, %zu values compared, %zu different\n", fileCount, comparisons, failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
