#pragma once
#ifndef ES_APP_FILE_DATA_H
#define ES_APP_FILE_DATA_H

#include "utils/FileSystemUtil.h"
#include "MetaData.h"
#include <unordered_map>
#include <unordered_set>
#include <memory>
#include <vector>
#include <stack>
#include "KeyboardMapping.h"
#include "SystemData.h"
#include "SaveState.h"
#include "BindingManager.h"

class Window;
struct SystemEnvironmentData;
struct ParentChildIndex;

enum FileType
{
	GAME = 1,   // Cannot have children.
	FOLDER = 2,
	PLACEHOLDER = 3
};

enum FileChangeType
{
	FILE_ADDED,
	FILE_METADATA_CHANGED,
	FILE_REMOVED,
	FILE_SORTED
};

enum NetPlayMode
{
	DISABLED,
	CLIENT,
	SERVER,	
	SPECTATOR
};

class Challenge;
struct VersusMatch;

struct GetFileContext
{
	bool showHiddenFiles;
	bool filterKidGame;
	std::set<std::string> hiddenExtensions;
};

struct LaunchGameOptions
{
	LaunchGameOptions()
	{
		netPlayMode = NetPlayMode::DISABLED;
		port = 0;
		saveStateInfo = nullptr;
		isSaveStateInfoTemporary = false;
		forceShowSaveState = false;
		versionSelected = false;
	}

	int netPlayMode;
	std::string ip;
	int port;
	std::string session;

	std::string core;
	std::string netplayClientPassword;

	SaveState*	saveStateInfo;
	bool isSaveStateInfoTemporary;
	bool forceShowSaveState;
	bool versionSelected;   // parent / clone group: the version to launch is already chosen

	std::shared_ptr<const Challenge> challenge;   // played for its ranking: the emulator is locked
	std::vector<int64_t> challengeScores;         // the scores to beat
	std::shared_ptr<const VersusMatch> versus;    // a match against a friend: the emulator is locked too

	// No save state, control center, nor RomM saves
	bool isLocked() const
	{
		return challenge != nullptr || versus != nullptr;
	}
};

class FolderData;

// A tree node that holds information for a file.
class FileData : public IKeyboardMapContainer, public IBindable
{
public:
	FileData(FileType type, const std::string& path, SystemData* system);
	~FileData() override;

	static FileData* GetRunningGame() { return mRunningGame; }

	// Asks the next end of this game to start it again on one of its save states. The control
	// center uses it before requesting the emulator to quit.
	void requestRestartAtState(SaveState* state);

	virtual const std::string& getName();

	inline FileType getType() const { return mType; }

	inline FolderData* getParent() const { return mParent; }
	inline void setParent(FolderData* parent) { mParent = parent; }

	inline SystemData* getSystem() const { return mSystem; }

	virtual const std::string getPath() const;
	const std::string getBreadCrumbPath();

	virtual SystemEnvironmentData* getSystemEnvData() const;

	virtual const std::string getThumbnailPath(bool fallbackWithImage = true);
	virtual const std::string getVideoPath();
	virtual const std::string getMarqueePath();
	virtual const std::string getImagePath();

	virtual const std::string getCore(bool resolveDefault = true);
	virtual const std::string getEmulator(bool resolveDefault = true);

	virtual bool isNetplaySupported();

	void setCore(const std::string value);
	void setEmulator(const std::string value);

	virtual bool getHidden() const;
	virtual bool getFavorite() const;
	virtual bool getKidGame() const;
	virtual bool hasCheevos();

	// Parent / clone groups (FileDataVersions.cpp): the gamelist shows one entry per group, its default version
	FileData* getParentGame() const;
	std::vector<FileData*> getChildGames() const;
	FileData* getVersionGroupParent();
	FileData* getMediaParentGame() const;
	bool hasVersions();
	FileData* getDefaultVersion();
	void setDefaultVersion(FileData* version);
	bool askVersionAtLaunch();

	bool hasAnyMedia();
	std::vector<std::string> getFileMedias();

	const std::string getConfigurationName();

	inline bool isPlaceHolder()
	{
		return mType == PLACEHOLDER;
	};

	// RomM game listed but not downloaded yet (follows the source game for collection entries).
	bool isRemote();
	inline void setRemote(bool remote)
	{
		mRemote = remote;
	}

	virtual std::string getKey();
	bool isArcadeAsset();
	bool isVerticalArcadeGame();
	bool isLightGunGame();
	bool isWheelGame();
	bool isTrackballGame();
	bool isSpinnerGame();
	inline std::string getFullPath() { return getPath(); };
	inline std::string getFileName() { return Utils::FileSystem::getFileName(getPath()); };
	virtual FileData* getSourceFileData();
	virtual std::string getSystemName() const;

	// Returns our best guess at the "real" name for this file (will attempt to perform MAME name translation)
	virtual std::string& getDisplayName();

	// As above, but also remove parenthesis
	std::string getCleanName();

	std::string getlaunchCommand(bool includeControllers = true) { LaunchGameOptions options; return getlaunchCommand(options, includeControllers); };
	std::string getlaunchCommand(LaunchGameOptions& options, bool includeControllers = true);

	bool		launchGame(Window* window, LaunchGameOptions options = LaunchGameOptions());

	static void resetSettings();

	virtual const MetaDataList& getMetadata() const { return mMetadata; }
	virtual MetaDataList& getMetadata() { return mMetadata; }

	// NOLINTNEXTLINE(performance-unnecessary-value-param,performance-use-std-move)
	void setMetadata(MetaDataList value)
	{
		getMetadata() = value;
	}

	std::string getMetadata(MetaDataId key) const { return getMetadata().get(key); }
	void setMetadata(MetaDataId key, const std::string& value) { return getMetadata().set(key, value); }

	void detectLanguageAndRegion(bool overWrite);

	void deleteGameFiles();

	void checkCrc32(bool force = false);
	void checkMd5(bool force = false);
	void checkCheevosHash(bool force = false);

	void importP2k(const std::string& p2k);
	std::string convertP2kFile();
	bool hasP2kFile();

	bool hasKeyboardMapping() override;
	KeyMappingFile getKeyboardMapping() override;
	bool isFeatureSupported(EmulatorFeatures::Features feature);
	bool isExtensionCompatible();

	std::string getCurrentGameSetting(const std::string& settingName);

	bool hasContentFiles();
	std::set<std::string> getContentFiles();

	void setSelectedGame();

	std::pair<int, int> parsePlayersRange();

	// IBindable
	BindableProperty getProperty(const std::string& name) override;
	std::string getBindableTypeName()  override { return "game"; }
	IBindable*  getBindableParent() override;

	std::string getGenre();
	std::string getSortName() const;

private:
	std::string getKeyboardMappingFilePath();
	std::string getMessageFromExitCode(int exitCode);
	MetaDataList mMetadata;

protected:	
	std::string  findLocalArt(const std::string& type = "", std::vector<std::string> exts = { ".png", ".jpg" });

	static FileData* mRunningGame;

	FolderData* mParent;
	std::string mPath;
	FileType mType;
	bool mRemote;   // fits in the padding before mSystem : no size change
	SystemData* mSystem;
	std::string* mDisplayName;
};

class CollectionFileData : public FileData
{
public:
	CollectionFileData(FileData* file, SystemData* system);
	~CollectionFileData() override;
	const std::string& getName() override;	
	FileData* getSourceFileData() override;
	std::string getKey() override;
	const std::string getPath() const override;

	std::string getSystemName() const override;
	SystemEnvironmentData* getSystemEnvData() const override;

	const MetaDataList& getMetadata() const override { return mSourceFileData->getMetadata(); }
	MetaDataList& getMetadata() override { return mSourceFileData->getMetadata(); }
	std::string& getDisplayName() override { return mSourceFileData->getDisplayName(); }

private:
	// needs to be updated when metadata changes
	FileData* mSourceFileData;
};

class FolderData : public FileData
{
	friend class FileData;
	friend class SystemData;

public:
	FolderData(const std::string& startpath, SystemData* system, bool ownsChildrens = true);
	~FolderData() override;

	inline bool isVirtualStorage() { return !mOwnsChildrens; }
	inline bool isVirtualFolderDisplay() { return mIsDisplayableAsVirtualFolder && !mOwnsChildrens; }

	void enableVirtualFolderDisplay(bool value) { mIsDisplayableAsVirtualFolder = value; };
	bool isVirtualFolderDisplayEnabled() { return mIsDisplayableAsVirtualFolder; };

	FileData* FindByPath(const std::string& path);

	inline const std::vector<FileData*>& getChildren() const { return mChildren; }
	const std::vector<FileData*> getChildrenListToDisplay();
	std::shared_ptr<std::vector<FileData*>> findChildrenListToDisplayAtCursor(FileData* toFind, std::stack<FileData*>& stack);

	std::vector<FileData*> getFilesRecursive(unsigned int typeMask, bool displayedOnly = false, SystemData* system = nullptr, bool includeVirtualStorage = true) const;
	std::vector<FileData*> getFlatGameList(bool displayedOnly, SystemData* system) const;

	void addChild(FileData* file, bool assignParent = true); // Error if mType != FOLDER
	void removeChild(FileData* file); //Error if mType != FOLDER
	void bulkRemoveChildren(std::vector<FileData*>& mChildren, const std::unordered_set<FileData*>& filesToRemove); //Error if mType != FOLDER

	void createChildrenByFilenameMap(std::unordered_map<std::string, FileData*>& map);

	FileData* findUniqueGameForFolder();

	// Parent / clone index of the whole tree, built on first use and after invalidateParentChildIndex()
	FileData* findParentGame(const FileData* game);
	std::vector<FileData*> findChildGames(const FileData* game);
	static void invalidateParentChildIndex();

	void clear();
	void removeVirtualFolders();
	void removeFromVirtualFolders(FileData* game);

private:
	void getFilesRecursiveWithContext(std::vector<FileData*>& out, unsigned int typeMask, GetFileContext* filter, bool displayedOnly, SystemData* system, bool includeVirtualStorage) const;


	std::vector<FileData*> mChildren;
	bool	mOwnsChildrens;
	bool	mIsDisplayableAsVirtualFolder;

	ParentChildIndex* getParentChildIndex();
	std::shared_ptr<ParentChildIndex> mParentChildIndex;
};

#endif // ES_APP_FILE_DATA_H
