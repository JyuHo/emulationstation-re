#pragma once
#ifndef ES_APP_SYSTEM_DATA_H
#define ES_APP_SYSTEM_DATA_H

#include "PlatformId.h"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include <map>
#include <set>
#include "utils/XmlNode.h"
#include <unordered_map>
#include <unordered_set>
#include "FileFilterIndex.h"
#include "KeyboardMapping.h"
#include "math/Vector2f.h"
#include "CustomFeatures.h"
#include "utils/VectorEx.h"
#include "BindingManager.h"

class FileData;
class FolderData;
class ThemeData;
class Window;
class SaveStateRepository;

struct GameCountInfo
{
	int visibleGames;
	int totalGames;
	int playCount;
	int favoriteCount;
	int hiddenCount;
	int gamesPlayed;
	long playTime;
	std::string mostPlayed;
	std::string lastPlayedDate;
};

struct SystemMetadata
{
	std::string name;
	std::string fullName;
	std::string themeFolder;
	std::string manufacturer;
	int releaseYear;
	std::string hardwareType;
};

struct SystemEnvironmentData
{
	SystemEnvironmentData()
	{
		mAutoUngroup = false;
	}

	std::string mStartPath;
	std::set<std::string> mSearchExtensions;
	std::string mLaunchCommand;
	std::set<PlatformIds::PlatformId> mPlatformIds;
	std::string mGroup;
	bool mAutoUngroup;

	inline bool isValidExtension(const std::string& extension)
	{
		return mSearchExtensions.find(extension) != mSearchExtensions.cend();
	}
};

class SystemData;

class BindableRandom : public IBindable
{
  public:
	BindableRandom(SystemData* system);

	BindableProperty getProperty(const std::string& name) override;

	std::string getBindableTypeName() override
	{
		return "random";
	}
	IBindable* getBindableParent() override
	{
		return nullptr;
	};

  private:
	SystemData* mSystem;
	std::string mRandom;
};

// A configured game system (console, computer, collection or group).
//
// SystemData owns the metadata, the emulator list, the root folder, the
// gamelist and the filter index. It also resolves the theme, the launch
// command and the per-system settings. The static registry (sSystemVector)
// is populated by loadConfig() and consumed by the system and game list
// views. Systems can be real game systems, collections or groups of systems;
// the flags below keep those cases explicit.
//
// Loading, features, theme, emulator and settings helpers are implemented in
// the companion SystemData*.cpp files.
class SystemData : public IKeyboardMapContainer, public IBindable
{
  public:
	SystemData(const SystemMetadata& type, SystemEnvironmentData* envData, std::vector<EmulatorData>* pEmulators, bool CollectionSystem = false, bool groupedSystem = false, bool withTheme = true, bool loadThemeOnlyIfElements = false);
	~SystemData() override;

	static SystemData* getSystem(const std::string& name);
	static SystemData* getFirstVisibleSystem();

	inline FolderData* getRootFolder() const
	{
		return mRootFolder;
	};
	inline const std::string& getName() const
	{
		return mMetadata.name;
	}
	inline const std::string& getFullName() const
	{
		return mMetadata.fullName;
	}
	inline const std::string& getStartPath() const
	{
		return mEnvData->mStartPath;
	}
	inline const std::set<std::string>& getExtensions() const
	{
		return mEnvData->mSearchExtensions;
	}
	inline const std::string& getThemeFolder() const
	{
		return mMetadata.themeFolder;
	}
	inline SystemEnvironmentData* getSystemEnvData() const
	{
		return mEnvData;
	}
	inline const std::set<PlatformIds::PlatformId>& getPlatformIds() const
	{
		return mEnvData->mPlatformIds;
	}
	inline bool hasPlatformId(PlatformIds::PlatformId id)
	{
		if (!mEnvData)
			return false;
		return mEnvData->mPlatformIds.find(id) != mEnvData->mPlatformIds.cend();
	}
	// Its number in es_rust_library.h
	uint32_t getLibraryId() const
	{
		return mLibraryId;
	}
	inline const SystemMetadata& getSystemMetadata() const
	{
		return mMetadata;
	}

	inline const std::shared_ptr<ThemeData>& getTheme() const
	{
		return mTheme;
	}

	std::string getGamelistPath(bool forWrite) const;
	bool hasGamelist() const;
	std::string getThemePath() const;

	GameCountInfo* getGameCountInfo();
	void updateDisplayedGameCount();

	static bool IsManufacturerSupported;
	static bool hasDirtySystems();
	static void deleteSystems();
	static bool loadConfig(Window* window = nullptr);   // Load the system config file at getConfigPath(). Returns true if no errors were encountered. An example will be written if the file doesn't exist.
	static std::string getConfigPath();

	int getIndexDirectoryDepth();
	bool isArcadeAsset(const std::string& path);   // a BIOS or a device of an arcade machine: not a game

	bool loadFeatures();

	static VectorEx<SystemData*> sSystemVector;

	inline std::vector<SystemData*>::const_iterator getIterator() const
	{
		return std::find(sSystemVector.cbegin(), sSystemVector.cend(), this);
	};
	inline bool isCollection()
	{
		return mIsCollectionSystem;
	};
	inline bool isGameSystem()
	{
		return mIsGameSystem;
	};

	inline bool isGroupSystem()
	{
		return mIsGroupSystem;
	};
	bool isGroupChildSystem();

	bool isVisible();
	bool isHidden()
	{
		return mHidden;
	}   // This flag is different from !isVisible because it only returns the user setting

	SystemData* getNext() const;
	SystemData* getPrev() const;
	static SystemData* getRandomSystem();
	FileData* getRandomGame();

	// Load or re-load theme.
	void loadTheme();

	FileFilterIndex* getIndex(bool createIndex);

	void deleteIndex();

	void removeFromIndex(FileData* game)
	{
		if (mFilterIndex != nullptr)
			mFilterIndex->removeFromIndex(game);
	};

	void addToIndex(FileData* game)
	{
		if (mFilterIndex != nullptr)
			mFilterIndex->addToIndex(game);
	};

	void resetFilters()
	{
		if (mFilterIndex != nullptr)
			mFilterIndex->resetFilters();
	};

	void resetIndex()
	{
		if (mFilterIndex != nullptr)
			mFilterIndex->resetIndex();
	};

	void setUIModeFilters()
	{
		if (mFilterIndex != nullptr)
			mFilterIndex->setUIModeFilters();
	}

	const std::vector<EmulatorData>& getEmulators() const
	{
		return mEmulators;
	}

	unsigned int getSortId() const
	{
		return mSortId;
	};
	void setSortId(const unsigned int sortId = 0);

	std::string getSystemViewMode() const
	{
		if (mViewMode == "automatic")
			return "";
		else
			return mViewMode;
	};
	bool setSystemViewMode(std::string newViewMode, Vector2f gridSizeOverride = Vector2f(0, 0), bool setChanged = true);

	Vector2f getGridSizeOverride();

	void setGamelistHash(size_t size)
	{
		mGameListHash = size;
	}
	size_t getGamelistHash()
	{
		return mGameListHash;
	}

	bool isNetplaySupported();
	bool isCheevosSupported();

	static bool isNetplayActivated();

	SystemData* getParentGroupSystem();

	static std::unordered_set<std::string> getAllGroupNames();
	static std::unordered_set<std::string> getGroupChildSystemNames(const std::string& groupName);

	std::string getEmulator(bool resolveDefault = true);
	std::string getCore(bool resolveDefault = true);

	std::string getDefaultEmulator();
	std::string getDefaultCore(const std::string& emulatorName = "");

	std::string getLaunchCommand(const std::string& emulatorName, const std::string& coreName);

	bool isCurrentFeatureSupported(EmulatorFeatures::Features feature);
	bool isFeatureSupported(std::string emulatorName, std::string coreName, EmulatorFeatures::Features feature);
	CustomFeatures getCustomFeatures(std::string emulatorName, std::string coreName);
	std::string getCompatibleCoreNames(EmulatorFeatures::Features feature);

	bool hasFeatures();
	bool hasEmulatorSelection();

	FileFilterIndex* getFilterIndex()
	{
		return mFilterIndex;
	}

	static SystemData* loadSystem(const std::string& systemName, bool fullMode = true);

	bool hasKeyboardMapping() override;
	KeyMappingFile getKeyboardMapping() override;

	bool shouldExtractHashesFromArchives();

	bool getShowFilenames();
	bool getShowParentFolder();
	bool getShowFavoritesFirst();
	bool getShowFavoritesIcon();
	bool getShowCheevosIcon();
	int getShowFlags();
	int getShowTags();
	std::string getFolderViewMode();
	bool getBoolSetting(const std::string& settingName);

	static void resetSettings();

	SaveStateRepository* getSaveStateRepository();

	// IBindable
	BindableProperty getProperty(const std::string& name) override;
	IBindable* getRandomBindable();
	std::string getBindableTypeName() override
	{
		return "system";
	}

  private:
	std::string getKeyboardMappingFilePath();
	SystemData* getNeighbor(bool isAfter) const;
	static void createGroupedSystems();
	uint32_t addToLibrary();
	void setRootFolder(const std::string& path);
	static SystemData* createGroup(const std::string& name, const SystemData* firstChild);

	size_t mGameListHash;

	bool mIsCollectionSystem;
	bool mIsGameSystem;
	bool mIsGroupSystem;

	int mIsCheevosSupported;

	SystemMetadata mMetadata;

	SystemEnvironmentData* mEnvData;
	const uint32_t mLibraryId;
	std::shared_ptr<ThemeData> mTheme;

	// maxDepth : maximum subdirectory depth to scan in the roms/<system> folder (0 = unlimited)
	void scanGames(std::unordered_map<std::string, FileData*>& fileMap, int maxDepth);
	void indexAllGameFilters(const FolderData* folder);
	void setIsGameSystemStatus();
	void removeMultiDiskContent(std::unordered_map<std::string, FileData*>& fileMap);

	static SystemData* loadSystem(const Utils::Xml::Node& system, bool fullMode = true);
	static void loadAdditionnalConfig(Utils::Xml::Node& srcSystems);

	FileFilterIndex* mFilterIndex;

	FolderData* mRootFolder;
	BindableRandom* mBindableRandom;

	std::vector<EmulatorData> mEmulators;

	unsigned int mSortId;
	std::string mViewMode;
	Vector2f mGridSizeOverride;

	std::shared_ptr<bool> mShowFilenames;

	GameCountInfo* mGameCountInfo;
	SaveStateRepository* mSaveRepository;

	bool mHidden;
};

#endif   // ES_APP_SYSTEM_DATA_H
