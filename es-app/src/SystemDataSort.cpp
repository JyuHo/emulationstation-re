// Sort and grid overrides for the system view.
#include "SystemData.h"
#include "SystemDataSortHost.h"
#include "utils/RustText.h"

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

using namespace Utils;

void SystemData::setSortId(const unsigned int sortId)
{
	mSortId = sortId;
	Settings::getInstance()->setInt(systemSettingKey(getName(), "sort"), mSortId);
}

bool SystemData::setSystemViewMode(std::string newViewMode, Vector2f gridSizeOverride, bool setChanged)
{
	const SystemViewModeUpdate update = systemViewModeChange(mViewMode, newViewMode, mGridSizeOverride.x(), mGridSizeOverride.y(),
	    gridSizeOverride.x(), gridSizeOverride.y(), gridSizeOverride.toString());
	if (!update.changed)
		return false;

	mGridSizeOverride = gridSizeOverride;
	mViewMode = update.mode;

	if (setChanged)
	{
		Settings::getInstance()->setString(systemSettingKey(getName(), "defaultView"), update.defaultView);
		Settings::getInstance()->setString(systemSettingKey(getName(), "gridSize"), update.gridSize);
	}

	return true;
}

Vector2f SystemData::getGridSizeOverride()
{
	return mGridSizeOverride;
}
