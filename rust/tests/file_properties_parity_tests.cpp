// Asks the Rust code and the C++ code that it replaced (reference/OldFileProperties.h) the properties and the
// parent bindable of the same made-up games, folders and systems, then compares. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust_file_properties.h"
#include "reference/OldFileProperties.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace
{
	using Utils::RustText::text;
	using Utils::RustText::view;

	using Kind = old_file_properties::BindableProperty;

	struct FakeModel;
	struct FakeFile;

	struct FakeSystem : old_file_properties::Bindable
	{
		FakeModel* model = nullptr;
		std::string fullName;
		bool collection = false;
		bool groupChild = false;
		bool group = false;
		FakeSystem* parentGroup = nullptr;
		std::string folderViewMode;
		FakeFile* rootFolder = nullptr;

		bool isCollection() const
		{
			return collection;
		}
		bool isGroupChildSystem() const
		{
			return groupChild;
		}
		bool isGroupSystem() const
		{
			return group;
		}
		FakeSystem* getParentGroupSystem() const
		{
			return parentGroup;
		}
		std::string getFolderViewMode() const
		{
			return folderViewMode;
		}
		FakeFile* getRootFolder() const
		{
			return rootFolder;
		}
		const std::string& getFullName() const
		{
			return fullName;
		}
		bool hasSaveStates(const FakeFile* file) const;
	};

	struct FakeMetaData
	{
		struct Field
		{
			std::string value;
			old_file_properties::MetaDataType type = old_file_properties::MD_STRING;
		};

		std::map<std::string, Field> fields;

		bool exists(const std::string& key) const
		{
			return fields.find(key) != fields.cend();
		}

		std::string get(const std::string& key) const
		{
			auto it = fields.find(key);
			return it != fields.cend() ? it->second.value : "";
		}

		old_file_properties::MetaDataType getType(const std::string& key) const
		{
			auto it = fields.find(key);
			return it != fields.cend() ? it->second.type : old_file_properties::MD_STRING;
		}
	};

	struct FakeDateTime
	{
		int64_t time = 0;

		bool isValid() const
		{
			return time != 0;
		}
		int64_t getTime() const
		{
			return time;
		}
	};

	struct FakeFile
	{
		FakeModel* model = nullptr;
		old_file_properties::FileType type = old_file_properties::GAME;
		FakeFile* parent = nullptr;
		FakeSystem* system = nullptr;
		FakeFile* source = nullptr;

		std::string name;
		std::string path;
		std::string genre;
		std::string imagePath;
		std::string thumbnailPath;
		std::string videoPath;
		std::string marqueePath;
		std::string displayFull;
		std::string displayNoFavorite;
		std::string displayNoTags;

		bool favorite = false;
		bool hidden = false;
		bool kidGame = false;
		bool lightGun = false;
		bool wheel = false;
		bool trackball = false;
		bool spinner = false;
		bool cheevos = false;
		bool remote = false;
		bool keyboardMapping = false;
		bool virtualDisplay = false;
		bool uniqueGame = false;
		bool saveStateEnabledFlag = false;
		bool saveStateExistsFlag = false;

		std::string breadcrumb;
		FakeMetaData metadata;
		std::vector<FakeFile*> children;

		std::string getName() const
		{
			return name;
		}
		std::string getPath() const
		{
			return path;
		}
		old_file_properties::FileType getType() const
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
		FakeMetaData& getMetadata() const
		{
			return getSourceFileData()->metadata;
		}

		std::string getImagePath() const
		{
			return imagePath;
		}
		std::string getThumbnailPath(bool) const
		{
			return thumbnailPath;
		}
		std::string getVideoPath() const
		{
			return videoPath;
		}
		std::string getMarqueePath() const
		{
			return marqueePath;
		}
		bool getFavorite() const
		{
			return favorite;
		}
		bool getHidden() const
		{
			return hidden;
		}
		bool getKidGame() const
		{
			return kidGame;
		}
		bool isLightGunGame() const
		{
			return lightGun;
		}
		bool isWheelGame() const
		{
			return wheel;
		}
		bool isTrackballGame() const
		{
			return trackball;
		}
		bool isSpinnerGame() const
		{
			return spinner;
		}
		bool hasCheevos() const
		{
			return cheevos;
		}
		bool isRemote() const
		{
			return remote;
		}
		std::string getGenre() const
		{
			return genre;
		}
		bool hasKeyboardMapping() const
		{
			return keyboardMapping;
		}

		std::string getDisplayName(bool showFolderIcon, bool favoriteIcon, bool tagIcons) const
		{
			if (showFolderIcon && favoriteIcon && tagIcons)
				return displayFull;
			if (!showFolderIcon && !favoriteIcon && tagIcons)
				return displayNoFavorite;
			if (!showFolderIcon && !favoriteIcon && !tagIcons)
				return displayNoTags;
			return "";
		}

		bool isVirtualFolderDisplay() const
		{
			return virtualDisplay;
		}
		FakeFile* findUniqueGameForFolder() const
		{
			return uniqueGame ? const_cast<FakeFile*>(this) : nullptr;
		}
		size_t getChildCount() const
		{
			return children.size();
		}
		const std::vector<FakeFile*>& getChildren() const
		{
			return children;
		}
		std::string getBreadCrumbPath() const
		{
			return breadcrumb;
		}
		bool preloadMedias() const;
		bool exists(const std::string& path) const;
		FakeDateTime dateTime(const std::string& value) const;
		std::string timeToString(int64_t time, const std::string& format) const;
		bool saveStateEnabled() const
		{
			return saveStateEnabledFlag;
		}
	};

	struct FakeModel
	{
		bool preloadMedias = false;
		std::vector<std::unique_ptr<FakeSystem>> systems;
		std::vector<std::unique_ptr<FakeFile>> files;

		bool exists(const std::string& path) const
		{
			if (path.empty())
				return false;
			uint64_t hash = 1469598103934665603ull;
			for (unsigned char byte : path)
				hash = (hash ^ byte) * 1099511628211ull;
			return hash % 3 != 0;
		}

		int64_t toTime(const std::string& value) const
		{
			if (value.empty() || value == "0" || value == "not-a-date-time" || value == "bad" || value == "00000000T000000")
				return 0;

			uint64_t hash = 1469598103934665603ull;
			for (unsigned char byte : value)
				hash = (hash ^ byte) * 1099511628211ull;
			return static_cast<int64_t>(hash % 2000000000ull + 1);
		}

		std::string formatTime(int64_t time, const std::string& format) const
		{
			return format + ":" + std::to_string(time);
		}
	};

	bool FakeSystem::hasSaveStates(const FakeFile* file) const
	{
		return file->saveStateExistsFlag;
	}
	bool FakeFile::preloadMedias() const
	{
		return model->preloadMedias;
	}
	bool FakeFile::exists(const std::string& value) const
	{
		return model->exists(value);
	}
	FakeDateTime FakeFile::dateTime(const std::string& value) const
	{
		return { model->toTime(value) };
	}
	std::string FakeFile::timeToString(int64_t time, const std::string& format) const
	{
		return model->formatTime(time, format);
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
			"0",
			"1",
			"2",
			"3",
			"4",
			"16",
			"1-4",
			"2+",
			"1-2+",
			"2-",
			"-12",
			"12.5",
			"0.5",
			"1.25",
			"-1",
			"123abc",
			"true",
			"false",
			"TRUE",
			"20240102T030405",
			"20231231T235959",
			"not-a-date-time",
			"bad",
			"/roms/a.pdf",
			"/manual.pdf",
			"manual",
			"magazine",
			"rating",
			"players",
			"releasedate",
		};
		return values;
	}

	std::string pick(const std::vector<std::string>& from)
	{
		return from[below(from.size())];
	}

	std::string randomText(size_t most = 5)
	{
		const auto& from = pieces();
		std::string value;
		for (size_t count = below(most + 1); count > 0; --count)
			value += pick(from);
		return value;
	}

	std::string randomPath()
	{
		if (below(7) == 0)
			return "..";
		static const std::vector<std::string> starts = { "", "/roms/", "C:\\games\\", "/été/", "/\xFF/" };
		std::string value = pick(starts);
		for (size_t count = below(4); count > 0; --count)
			value += pick(pieces());
		return value;
	}

	FakeSystem* addSystem(FakeModel& model)
	{
		model.systems.push_back(std::make_unique<FakeSystem>());
		FakeSystem* system = model.systems.back().get();
		system->model = &model;
		return system;
	}

	FakeFile* addFile(FakeModel& model)
	{
		model.files.push_back(std::make_unique<FakeFile>());
		FakeFile* file = model.files.back().get();
		file->model = &model;
		return file;
	}

	const std::vector<std::string>& metadataKeys()
	{
		static const std::vector<std::string> keys = {
			"name",
			"desc",
			"genre",
			"tags",
			"sortname",
			"emulator",
			"core",
			"image",
			"video",
			"marquee",
			"thumbnail",
			"fanart",
			"titleshot",
			"manual",
			"magazine",
			"map",
			"bezel",
			"cartridge",
			"boxart",
			"boxback",
			"wheel",
			"mix",
			"rating",
			"releasedate",
			"developer",
			"publisher",
			"family",
			"genres",
			"arcadesystemname",
			"players",
			"favorite",
			"hidden",
			"kidgame",
			"playcount",
			"lastplayed",
			"crc32",
			"md5",
			"gametime",
			"lang",
			"region",
			"cheevosHash",
			"cheevosId",
			"id",
			"multidisk",
			"parent",
			"defaultversion",
		};
		return keys;
	}

	const std::vector<std::string>& propertyNames()
	{
		static const std::vector<std::string> names = []()
		{
			std::vector<std::string> values = {
				"name",
				"rom",
				"stem",
				"path",
				"image",
				"thumbnail",
				"video",
				"marquee",
				"favorite",
				"hidden",
				"kidGame",
				"gunGame",
				"wheelGame",
				"trackballGame",
				"spinnerGame",
				"cheevos",
				"remote",
				"genre",
				"hasKeyboardMapping",
				"systemName",
				"fullName",
				"fullNameNoFavorite",
				"fullNameNoTags",
				"nameShort",
				"nameExtra",
				"collection",
				"system",
				"directory",
				"type",
				"stars",
				"folder",
				"isFolder",
				"virtualfolder",
				"placeHolder",
				"isPlaceHolder",
				"placeholder",
				"playerCount",
				"playercount",
				"hasManual",
				"hasmanual",
				"hasSaveState",
				"hassavestate",
				"savestate",
				"releaseyear",
				"releaseYear",
				"Favorite",
				"FAVORITE",
				"Name",
				"nameshort",
				"nameextra",
				"Collection",
				"System",
				"Directory",
				"Type",
				"Stars",
				"Folder",
				"IsFolder",
				"VirtualFolder",
				"PlaceHolder",
				"IsPlaceHolder",
				"Playercount",
				"HasManual",
				"HasSaveState",
				"ReleaseYear",
				"hasManual ",
				" fullName",
				std::string("name\0x", 6),
				std::string("\xFF", 1),
				std::string("developer\xFF", 10),
			};
			const auto& keys = metadataKeys();
			for (const auto& key : keys)
				if (std::find(values.cbegin(), values.cend(), key) == values.cend())
					values.push_back(key);
			return values;
		}();
		return names;
	}

	const std::vector<uint8_t>& metadataTypes()
	{
		static const std::vector<uint8_t> types = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 255 };
		return types;
	}

	void generateModel(FakeModel& model)
	{
		model.preloadMedias = below(5) == 0;

		const size_t systemCount = 1 + below(4);
		for (size_t i = 0; i < systemCount; i++)
		{
			FakeSystem* system = addSystem(model);
			system->fullName = randomText();
			system->collection = below(3) == 0;
			system->groupChild = below(3) == 0;
			system->group = below(4) == 0;
			static const std::vector<std::string> modes = { "never", "having multiple games", "always", "", "multiple" };
			system->folderViewMode = pick(modes);

			FakeFile* root = addFile(model);
			root->type = old_file_properties::FOLDER;
			root->system = system;
			system->rootFolder = root;
		}

		std::vector<FakeFile*> detached;
		for (size_t count = below(3); count > 0; --count)
		{
			FakeFile* folder = addFile(model);
			folder->type = old_file_properties::FOLDER;
			folder->system = model.systems[below(model.systems.size())].get();
			folder->parent = detached.empty() ? nullptr : detached.back();
			detached.push_back(folder);
		}

		for (auto& systemPtr : model.systems)
		{
			FakeSystem* system = systemPtr.get();
			FakeFile* root = system->rootFolder;
			root->parent = !detached.empty() && below(3) == 0 ? detached[below(detached.size())] : nullptr;

			const size_t folderCount = 1 + below(2);
			for (size_t f = 0; f < folderCount; f++)
			{
				FakeFile* folder = addFile(model);
				folder->type = old_file_properties::FOLDER;
				folder->parent = root;
				folder->system = below(3) == 0 ? model.systems[below(model.systems.size())].get() : system;
				root->children.push_back(folder);

				const size_t childCount = below(2) == 0 ? 1 : below(3);
				for (size_t c = 0; c < childCount; c++)
				{
					FakeFile* child = addFile(model);
					child->type = below(4) == 0 ? old_file_properties::PLACEHOLDER : old_file_properties::GAME;
					child->parent = folder;
					child->system = below(3) == 0 ? model.systems[below(model.systems.size())].get() : folder->system;
					folder->children.push_back(child);
				}
			}

			const size_t directCount = 1 + below(3);
			for (size_t d = 0; d < directCount; d++)
			{
				FakeFile* child = addFile(model);
				const size_t typeChoice = below(10);
				child->type = typeChoice == 0 ? old_file_properties::FOLDER
				    : typeChoice == 1         ? old_file_properties::PLACEHOLDER
				                              : old_file_properties::GAME;
				child->parent = root;
				child->system = below(3) == 0 ? model.systems[below(model.systems.size())].get() : system;
				root->children.push_back(child);
			}
		}

		for (auto& systemPtr : model.systems)
		{
			FakeSystem* system = systemPtr.get();
			const size_t choice = below(5);
			if (choice == 0)
				system->parentGroup = nullptr;
			else if (choice == 1)
				system->parentGroup = system;
			else
				system->parentGroup = model.systems[below(model.systems.size())].get();
		}

		for (auto& filePtr : model.files)
		{
			FakeFile* file = filePtr.get();
			file->name = randomText();
			file->path = randomPath();
			file->genre = randomText();
			file->imagePath = randomText();
			file->thumbnailPath = randomText();
			file->videoPath = randomText();
			file->marqueePath = randomText();
			file->displayFull = randomText();
			file->displayNoFavorite = randomText();
			file->displayNoTags = randomText();
			file->favorite = below(2) == 0;
			file->hidden = below(2) == 0;
			file->kidGame = below(2) == 0;
			file->lightGun = below(2) == 0;
			file->wheel = below(2) == 0;
			file->trackball = below(2) == 0;
			file->spinner = below(2) == 0;
			file->cheevos = below(2) == 0;
			file->remote = below(2) == 0;
			file->keyboardMapping = below(2) == 0;
			file->virtualDisplay = below(2) == 0;
			file->uniqueGame = below(2) == 0;
			file->breadcrumb = randomText();
			file->saveStateEnabledFlag = below(2) == 0;
			file->saveStateExistsFlag = below(2) == 0;

			for (const auto& key : metadataKeys())
			{
				FakeMetaData::Field field;
				field.value = randomText();
				const uint8_t raw = metadataTypes()[below(metadataTypes().size())];
				field.type = static_cast<old_file_properties::MetaDataType>(raw);
				file->metadata.fields[key] = std::move(field);
			}
		}

		if (model.files.size() > 1)
		{
			for (auto& filePtr : model.files)
			{
				if (below(3) == 0)
				{
					FakeFile* candidate = model.files[below(model.files.size())].get();
					if (candidate != filePtr.get())
						filePtr->source = candidate;
				}
			}
		}
	}

	void give(const std::string& value, void* out, EsAppend append)
	{
		append(out, reinterpret_cast<const uint8_t*>(value.data()), value.size());
	}

	void hostName(void*, void* file, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(file)->getName(), out, append);
	}

	void hostPath(void*, void* file, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(file)->getPath(), out, append);
	}

	void hostGenre(void*, void* file, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(file)->getGenre(), out, append);
	}

	void hostMediaPath(void*, void* file, uint8_t media, void* out, EsAppend append)
	{
		FakeFile* data = static_cast<FakeFile*>(file);
		switch (media)
		{
		case ES_FILE_MEDIA_IMAGE:
			give(data->getImagePath(), out, append);
			break;
		case ES_FILE_MEDIA_THUMBNAIL:
			give(data->getThumbnailPath(false), out, append);
			break;
		case ES_FILE_MEDIA_VIDEO:
			give(data->getVideoPath(), out, append);
			break;
		case ES_FILE_MEDIA_MARQUEE:
			give(data->getMarqueePath(), out, append);
			break;
		default:
			break;
		}
	}

	void hostDisplayName(void*, void* file, uint8_t name, void* out, EsAppend append)
	{
		FakeFile* data = static_cast<FakeFile*>(file);
		switch (name)
		{
		case ES_FILE_DISPLAY_NAME_FULL:
			give(data->getDisplayName(true, true, true), out, append);
			break;
		case ES_FILE_DISPLAY_NAME_NO_FAVORITE:
			give(data->getDisplayName(false, false, true), out, append);
			break;
		case ES_FILE_DISPLAY_NAME_NO_TAGS:
			give(data->getDisplayName(false, false, false), out, append);
			break;
		default:
			break;
		}
	}

	void hostSystemFullName(void*, void* system, void* out, EsAppend append)
	{
		give(static_cast<FakeSystem*>(system)->getFullName(), out, append);
	}

	bool hostFlag(void*, void* file, uint8_t flag)
	{
		FakeFile* data = static_cast<FakeFile*>(file);
		switch (flag)
		{
		case ES_FILE_FLAG_FAVORITE:
			return data->getFavorite();
		case ES_FILE_FLAG_HIDDEN:
			return data->getHidden();
		case ES_FILE_FLAG_KID_GAME:
			return data->getKidGame();
		case ES_FILE_FLAG_LIGHT_GUN:
			return data->isLightGunGame();
		case ES_FILE_FLAG_WHEEL:
			return data->isWheelGame();
		case ES_FILE_FLAG_TRACKBALL:
			return data->isTrackballGame();
		case ES_FILE_FLAG_SPINNER:
			return data->isSpinnerGame();
		case ES_FILE_FLAG_CHEEVOS:
			return data->hasCheevos();
		case ES_FILE_FLAG_REMOTE:
			return data->isRemote();
		case ES_FILE_FLAG_KEYBOARD_MAPPING:
			return data->hasKeyboardMapping();
		default:
			return false;
		}
	}

	bool hostMetadataExists(void*, void* file, EsText key)
	{
		return static_cast<FakeFile*>(file)->getMetadata().exists(text(key));
	}

	void hostMetadataValue(void*, void* file, EsText key, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(file)->getMetadata().get(text(key)), out, append);
	}

	uint8_t hostMetadataType(void*, void* file, EsText key)
	{
		return static_cast<uint8_t>(static_cast<FakeFile*>(file)->getMetadata().getType(text(key)));
	}

	bool hostPreloadMedias(void* context)
	{
		return static_cast<FakeModel*>(context)->preloadMedias;
	}

	bool hostExists(void* context, EsText path)
	{
		return static_cast<FakeModel*>(context)->exists(text(path));
	}

	int64_t hostToTime(void* context, EsText value)
	{
		return static_cast<FakeModel*>(context)->toTime(text(value));
	}

	void hostFormatTime(void* context, int64_t time, EsText format, void* out, EsAppend append)
	{
		give(static_cast<FakeModel*>(context)->formatTime(time, text(format)), out, append);
	}

	bool hostSaveStateEnabled(void*, void* file)
	{
		return static_cast<FakeFile*>(file)->saveStateEnabled();
	}

	bool hostSaveStateExists(void*, void* file)
	{
		FakeFile* data = static_cast<FakeFile*>(file);
		return data->getSourceFileData()->getSystem()->hasSaveStates(data);
	}

	uint8_t hostFileType(void*, void* file)
	{
		return static_cast<uint8_t>(static_cast<FakeFile*>(file)->getType());
	}

	void* hostParent(void*, void* file)
	{
		return static_cast<FakeFile*>(file)->getParent();
	}

	void* hostSystem(void*, void* file)
	{
		return static_cast<FakeFile*>(file)->getSystem();
	}

	void* hostSourceSystem(void*, void* file)
	{
		return static_cast<FakeFile*>(file)->getSourceFileData()->getSystem();
	}

	bool hostIsCollection(void*, void* system)
	{
		return static_cast<FakeSystem*>(system)->isCollection();
	}

	bool hostIsGroupChild(void*, void* system)
	{
		return static_cast<FakeSystem*>(system)->isGroupChildSystem();
	}

	bool hostIsGroup(void*, void* system)
	{
		return static_cast<FakeSystem*>(system)->isGroupSystem();
	}

	void* hostParentGroup(void*, void* system)
	{
		return static_cast<FakeSystem*>(system)->getParentGroupSystem();
	}

	void hostFolderViewMode(void*, void* system, void* out, EsAppend append)
	{
		give(static_cast<FakeSystem*>(system)->getFolderViewMode(), out, append);
	}

	void* hostRootFolder(void*, void* system)
	{
		return static_cast<FakeSystem*>(system)->getRootFolder();
	}

	void* hostSystemBindable(void*, void* system)
	{
		if (system == nullptr)
			return nullptr;
		return static_cast<old_file_properties::Bindable*>(static_cast<FakeSystem*>(system));
	}

	size_t hostFolderChildCount(void*, void* folder)
	{
		return static_cast<FakeFile*>(folder)->getChildCount();
	}

	void hostFolderChildren(void*, void* folder, void* out, EsFileChildrenAdd add)
	{
		for (FakeFile* child : static_cast<FakeFile*>(folder)->getChildren())
			add(out, child);
	}

	bool hostFolderUniqueGame(void*, void* folder)
	{
		return static_cast<FakeFile*>(folder)->findUniqueGameForFolder() != nullptr;
	}

	bool hostFolderVirtualDisplay(void*, void* folder)
	{
		return static_cast<FakeFile*>(folder)->isVirtualFolderDisplay();
	}

	void hostBreadcrumb(void*, void* folder, void* out, EsAppend append)
	{
		give(static_cast<FakeFile*>(folder)->getBreadCrumbPath(), out, append);
	}

	EsFilePropertiesHost makeHost(FakeModel& model)
	{
		return {
			&model,
			hostName,
			hostPath,
			hostGenre,
			hostMediaPath,
			hostDisplayName,
			hostSystemFullName,
			hostFlag,
			hostMetadataExists,
			hostMetadataValue,
			hostMetadataType,
			hostPreloadMedias,
			hostExists,
			hostToTime,
			hostFormatTime,
			hostSaveStateEnabled,
			hostSaveStateExists,
			hostFileType,
			hostParent,
			hostSystem,
			hostSourceSystem,
			hostIsCollection,
			hostIsGroupChild,
			hostIsGroup,
			hostParentGroup,
			hostFolderViewMode,
			hostRootFolder,
			hostSystemBindable,
			hostFolderChildCount,
			hostFolderChildren,
			hostFolderUniqueGame,
			hostFolderVirtualDisplay,
			hostBreadcrumb,
		};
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

	void fail(const char* what, int fileId, const std::string& property, const std::string& detail)
	{
		if (++failures <= 20)
			std::fprintf(stderr, "%s: file %d property \"%s\": %s\n", what, fileId, escape(property).c_str(), detail.c_str());
	}

	bool sameProperty(const EsFileProperty& rust, const std::string& rustText, const old_file_properties::BindableProperty& old, std::string& detail)
	{
		if (rust.kind != old.kind)
		{
			detail = "kind rust=" + std::to_string(rust.kind) + " old=" + std::to_string(old.kind);
			return false;
		}

		switch (rust.kind)
		{
		case Kind::String:
		case Kind::Path:
			if (rustText != old.text)
			{
				detail = "text rust=\"" + escape(rustText) + "\" old=\"" + escape(old.text) + "\"";
				return false;
			}
			return true;
		case Kind::Int:
			if (rust.integer != old.integer)
			{
				detail = "int rust=" + std::to_string(rust.integer) + " old=" + std::to_string(old.integer);
				return false;
			}
			return true;
		case Kind::Float:
			if (std::memcmp(&rust.number, &old.number, sizeof(double)) != 0)
			{
				detail = "float rust=" + std::to_string(rust.number) + " old=" + std::to_string(old.number);
				return false;
			}
			return true;
		case Kind::Bool:
			if (rust.boolean != old.boolean)
			{
				detail = std::string("bool rust=") + (rust.boolean ? "true" : "false") + " old=" + (old.boolean ? "true" : "false");
				return false;
			}
			return true;
		case Kind::BindableKind:
			if (rust.bindable != static_cast<void*>(old.bindable))
			{
				detail = "bindable differs";
				return false;
			}
			return true;
		default:
			return true;
		}
	}

	void compareFile(FakeModel& model, FakeFile* file, const EsFilePropertiesHost& host, int fileId)
	{
		(void)model;
		for (const auto& property : propertyNames())
		{
			++comparisons;
			std::string rustText;
			const EsFileProperty rust = es_file_property(&host, file, view(property), &rustText, Utils::RustText::append);
			const old_file_properties::BindableProperty old = old_file_properties::getProperty(file, property);
			std::string detail;
			if (!sameProperty(rust, rustText, old, detail))
				fail("property", fileId, property, detail);
		}

		for (size_t i = 0; i < 2; i++)
		{
			const std::string property = randomText(3);
			++comparisons;
			std::string rustText;
			const EsFileProperty rust = es_file_property(&host, file, view(property), &rustText, Utils::RustText::append);
			const old_file_properties::BindableProperty old = old_file_properties::getProperty(file, property);
			std::string detail;
			if (!sameProperty(rust, rustText, old, detail))
				fail("random property", fileId, property, detail);
		}

		const void* rustParent = es_file_bindable_parent(&host, file);
		const old_file_properties::Bindable* oldParent = old_file_properties::getBindableParent(file);
		++comparisons;
		if (rustParent != static_cast<const void*>(oldParent))
			fail("bindableParent", fileId, "", "parent differs");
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
		const EsFilePropertiesHost host = makeHost(model);
		for (size_t i = 0; i < model.files.size(); i++)
			compareFile(model, model.files[i].get(), host, static_cast<int>(i));
		fileCount += model.files.size();
	}

	std::printf("%zu made-up files, %zu properties and parents compared, %zu different\n", fileCount, comparisons, failures);
	return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
