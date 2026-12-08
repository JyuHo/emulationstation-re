#include "SystemData.h"

#include "SystemConf.h"
#include "romm/RommCatalog.h"
#include "utils/FileSystemUtil.h"
#include "utils/ThreadPool.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Gamelist.h"
#include "Log.h"
#include "utils/Platform.h"
#include "Settings.h"
#include "ThemeData.h"
#include "views/UIModeController.h"
#include <fstream>
#include "Window.h"
#include "LocaleES.h"
#include "utils/StringUtil.h"
#include "utils/Randomizer.h"
#include "views/ViewController.h"
#include "ThreadedHasher.h"
#include <unordered_set>
#include <algorithm>
#include <functional>
#include "SaveStateRepository.h"
#include "Paths.h"
#include "SystemRandomPlaylist.h"
#include "ThemeData.h"

#include <rapidjson/rapidjson.h>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

using namespace Utils;

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): fixed property table
std::map<std::string, std::function<BindableProperty(SystemData*)>> properties = {
	{ "name", [](SystemData* sys)
	    { return sys->getName(); } },
	{ "fullName", [](SystemData* sys)
	    { return sys->getFullName(); } },
	{ "manufacturer", [](SystemData* sys)
	    { return sys->getSystemMetadata().manufacturer; } },
	{ "theme", [](SystemData* sys)
	    { return sys->getThemeFolder(); } },
	{ "releaseYear", [](SystemData* sys)
	    { return sys->getSystemMetadata().releaseYear <= 0 ? std::string() : std::to_string(sys->getSystemMetadata().releaseYear); } },
	{ "hardwareType", [](SystemData* sys)
	    { return sys->getSystemMetadata().hardwareType.empty() ? "system" : sys->getSystemMetadata().hardwareType; } },
	{ "command", [](SystemData* sys)
	    { return sys->getSystemEnvData()->mLaunchCommand; } },
	{ "group", [](SystemData* sys)
	    { return sys->getSystemEnvData()->mGroup; } },
	{ "collection", [](SystemData* sys)
	    { return sys->isCollection(); } },
	{ "showManual", [](SystemData* sys)
	    { return sys->getBoolSetting("ShowManualIcon"); } },
	{ "showSaveStates", [](SystemData* sys)
	    { return sys->getBoolSetting("ShowSaveStates"); } },
	{ "showCheevos", [](SystemData* sys)
	    { return sys->getShowCheevosIcon() && sys->getBoolSetting("ShowCheevosIcon"); } },
	{ "showFlags", [](SystemData* sys)
	    { return sys->getShowFlags(); } },
	{ "showFavorites", [](SystemData* sys)
	    { return sys->getShowFavoritesIcon(); } },
	{ "showGun", [](SystemData* sys)
	    { return sys->getBoolSetting("ShowGunIconOnGames"); } },
	{ "showWheel", [](SystemData* sys)
	    { return sys->getBoolSetting("ShowWheelIconOnGames"); } },
	{ "showTrackball", [](SystemData* sys)
	    { return sys->getBoolSetting("ShowTrackballIconOnGames"); } },
	{ "showSpinner", [](SystemData* sys)
	    { return sys->getBoolSetting("ShowSpinnerIconOnGames"); } },
	{ "showParentFolder", [](SystemData* sys)
	    { return sys->getShowParentFolder(); } },
	{ "hasKeyboardMapping", [](SystemData* sys)
	    { return sys->hasKeyboardMapping(); } },
	{ "isCheevosSupported", [](SystemData* sys)
	    { return sys->isCheevosSupported(); } },
	{ "isNetplaySupported", [](SystemData* sys)
	    { return sys->isNetplaySupported(); } },
	{ "hasfilter", [](SystemData* sys)
	    { auto idx = sys->getIndex(false); return idx != nullptr && idx->isFiltered(); } },
	{ "filter", [](SystemData* sys)
	    { auto idx = sys->getIndex(false); return (idx != nullptr && idx->isFiltered() ? idx->getDisplayLabel(true) : BindableProperty::EmptyString); } },
};

VectorEx<SystemData*> SystemData::sSystemVector;
bool SystemData::IsManufacturerSupported = false;

SystemData::SystemData(const SystemMetadata& meta, SystemEnvironmentData* envData, std::vector<EmulatorData>* pEmulators, bool CollectionSystem, bool groupedSystem, bool withTheme, bool loadThemeOnlyIfElements)
    : mIsCollectionSystem(CollectionSystem), mIsGameSystem(true), mMetadata(meta), mEnvData(envData)
{
	mBindableRandom = nullptr;
	mSaveRepository = nullptr;
	mIsCheevosSupported = -1;
	mIsGroupSystem = groupedSystem;
	mGameListHash = 0;
	mGameCountInfo = nullptr;
	mSortId = Settings::getInstance()->getInt(getName() + ".sort");
	mGridSizeOverride = Vector2f(0, 0);

	mFilterIndex = nullptr;

	if (pEmulators != nullptr)
		mEmulators = *pEmulators;

	auto hiddenSystems = Settings::getInstance()->getHiddenSystems();
	mHidden = (mIsCollectionSystem ? withTheme : (hiddenSystems.find(getName()) != hiddenSystems.cend()));

	loadFeatures();

	// if it's an actual system, initialize it, if not, just create the data structure
	if (!mIsCollectionSystem && mIsGameSystem)
	{
		mRootFolder = new FolderData(mEnvData->mStartPath, this);
		mRootFolder->getMetadata().set(MetaDataId::Name, mMetadata.fullName);

		std::unordered_map<std::string, FileData*> fileMap;
		fileMap[mEnvData->mStartPath] = mRootFolder;

		int indexDepth = getIndexDirectoryDepth();
		if (!Settings::ParseGamelistOnly())
		{
			populateFolder(mRootFolder, fileMap, 0, indexDepth);

			// RomM games not present on disk (no-op unless RomM is enabled and synchronized)
			if (Romm::RommCatalog::isActive())
				Romm::RommCatalog::inject(this, fileMap, false);

			if (!UIModeController::LoadEmptySystems())
			{
				// With a depth limit, games may only be known from gamelist.xml : check after parsing it
				if (mRootFolder->getChildren().size() == 0 && indexDepth == 0)
					return;

				if (mHidden && !Settings::HiddenSystemsShowGames())
					return;
			}
		}

		if (!Settings::IgnoreGamelist())
		{
			if (!mHidden && Settings::PackGamelists())
				packGamelist(this);

			parseGamelist(this, fileMap);
		}

		// ParseGamelistOnly mode: the disk is not scanned, add RomM games once gamelist.xml is known
		if (Settings::ParseGamelistOnly() && Romm::RommCatalog::isActive())
			Romm::RommCatalog::inject(this, fileMap, true);

		if (indexDepth > 0 && !Settings::ParseGamelistOnly() && !UIModeController::LoadEmptySystems() && mRootFolder->getChildren().size() == 0)
			return;

		if (Settings::RemoveMultiDiskContent() || Settings::BuildMultiDiskContentCache())
			removeMultiDiskContent(fileMap);
	}
	else
	{
		// virtual systems are updated afterwards, we're just creating the data structure
		mRootFolder = new FolderData(mMetadata.fullName, this);
		mRootFolder->getMetadata().set(MetaDataId::Name, mMetadata.fullName);
	}

	mRootFolder->getMetadata().resetChangedFlag();

	if (withTheme && (!loadThemeOnlyIfElements || UIModeController::LoadEmptySystems() || mRootFolder->mChildren.size() > 0))
	{
		loadTheme();

		auto defaultView = Settings::getInstance()->getString(getName() + ".defaultView");
		auto gridSizeOverride = Vector2f::parseString(Settings::getInstance()->getString(getName() + ".gridSize"));
		setSystemViewMode(defaultView, gridSizeOverride, false);

		setIsGameSystemStatus();

		if (Settings::PreloadMedias())
			getSaveStateRepository();
	}
}

SystemData::~SystemData()
{
	if (mBindableRandom)
		delete mBindableRandom;

	if (mRootFolder)
		delete mRootFolder;

	if (!mIsCollectionSystem && mEnvData != nullptr)
		delete mEnvData;

	if (mSaveRepository != nullptr)
		delete mSaveRepository;

	if (mGameCountInfo != nullptr)
		delete mGameCountInfo;

	if (mFilterIndex != nullptr)
		delete mFilterIndex;
}
