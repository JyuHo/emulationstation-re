// Asks the Rust code and the C++ code that it replaced the paths and names of the same made-up
// files, folders and systems, then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_file_paths.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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
	}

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
			return "MAME:" + _mameName;
		}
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
			return ownPath;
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

	void* hostParentOf(void*, void* file)
	{
		return static_cast<FakeFile*>(file)->getParent();
	}

	void* hostSystemOf(void*, void* file)
	{
		return static_cast<FakeFile*>(file)->getSystem();
	}

	void* hostSourceSystem(void*, void* file)
	{
		return static_cast<FakeFile*>(file)->getSourceFileData()->getSystem();
	}

	void* hostRootFolder(void*, void* system)
	{
		return static_cast<FakeSystem*>(system)->getRootFolder();
	}

	void* hostParentGroup(void*, void* system)
	{
		return static_cast<FakeSystem*>(system)->getParentGroupSystem();
	}

	void hostName(void*, void* file, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(file)->getName(), out, append);
	}

	void hostPath(void*, void* file, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(file)->getPath(), out, append);
	}

	void hostOwnPath(void*, void* file, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(file)->getOwnPath(), out, append);
	}

	void hostStartPath(void*, void* file, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(file)->getSystemEnvData()->mStartPath, out, append);
	}

	void hostSystemName(void*, void* system, void* out, EsAppend append)
	{
		give(static_cast<FakeSystem*>(system)->getName(), out, append);
	}

	void hostCollectionBundleName(void* context, void* out, EsAppend append)
	{
		give(static_cast<FakeModel*>(context)->collectionBundleName, out, append);
	}

	void hostMetadataName(void*, void* file, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(file)->getMetadataName(), out, append);
	}

	void hostDisplayName(void*, void* file, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(file)->getDisplayName(), out, append);
	}

	void hostMameRealName(void*, EsText stem, void* out, EsAppend append)
	{
		const std::string name = Utils::RustText::text(stem);
		give(old_file_paths::MameNames::getInstance()->getRealName(name), out, append);
	}

	bool hostIsGame(void*, void* file)
	{
		return static_cast<FakeFile*>(file)->getType() == old_file_paths::GAME;
	}

	bool hostIsCollection(void*, void* system)
	{
		return static_cast<FakeSystem*>(system)->isCollection();
	}

	bool hostIsGroupChild(void*, void* system)
	{
		return static_cast<FakeSystem*>(system)->isGroupChildSystem();
	}

	bool hostIsArcadeOrNeoGeo(void*, void* system)
	{
		FakeSystem* data = static_cast<FakeSystem*>(system);
		return data->hasPlatformId(old_file_paths::PlatformIds::ARCADE) || data->hasPlatformId(old_file_paths::PlatformIds::NEOGEO);
	}

	bool hostShowFilenames(void*, void* system)
	{
		return static_cast<FakeSystem*>(system)->getShowFilenames();
	}

	EsFilePathsHost makeHost(FakeModel& model)
	{
		return {
			&model,
			hostParentOf,
			hostSystemOf,
			hostSourceSystem,
			hostRootFolder,
			hostParentGroup,
			hostName,
			hostPath,
			hostOwnPath,
			hostStartPath,
			hostSystemName,
			hostCollectionBundleName,
			hostMetadataName,
			hostDisplayName,
			hostMameRealName,
			hostIsGame,
			hostIsCollection,
			hostIsGroupChild,
			hostIsArcadeOrNeoGeo,
			hostShowFilenames,
		};
	}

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

	void compareFile(const EsFilePathsHost& host, FakeModel& model, FakeFile* file, size_t fileId)
	{
		std::string out;

		es_file_breadcrumb_path(&host, file, &out, Utils::RustText::append);
		compareText("breadcrumb", fileId, out, old_file_paths::getBreadCrumbPath(file, model.collectionBundleName));

		out.clear();
		es_file_configuration_name(&host, file, &out, Utils::RustText::append);
		compareText("configurationName", fileId, out, old_file_paths::getConfigurationName(file));

		out.clear();
		es_file_path(&host, file, &out, Utils::RustText::append);
		compareText("path", fileId, out, old_file_paths::getPath(file));

		out.clear();
		es_file_display_name(&host, file, &out, Utils::RustText::append);
		compareText("displayName", fileId, out, old_file_paths::getDisplayName(file));

		out.clear();
		es_file_name(&host, file, &out, Utils::RustText::append);
		compareText("name", fileId, out, old_file_paths::getName(file));
	}

	void runModel(FakeModel& model, size_t& fileCount)
	{
		const EsFilePathsHost host = makeHost(model);
		for (size_t i = 0; i < model.files.size(); i++)
			compareFile(host, model, model.files[i].get(), i);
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

	std::printf("%zu made-up files, %zu values compared, %zu different\n", fileCount, comparisons, failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
