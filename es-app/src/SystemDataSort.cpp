// Sort and grid overrides for the system view.
#include "SystemData.h"
#include "es_rust.h"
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
	Settings::getInstance()->setInt(getName() + ".sort", mSortId);
}

bool SystemData::setSystemViewMode(std::string newViewMode, Vector2f gridSizeOverride, bool setChanged)
{
	using Utils::RustText::view;
	const std::string viewMode = Utils::RustText::text(es_system_view_mode(view(newViewMode)));

	if (mViewMode == viewMode && gridSizeOverride == mGridSizeOverride)
		return false;

	mGridSizeOverride = gridSizeOverride;
	mViewMode = viewMode;

	if (setChanged)
	{
		Settings::getInstance()->setString(getName() + ".defaultView", Utils::RustText::text(es_system_view_mode(view(mViewMode))));
		const std::string grid = mGridSizeOverride.toString();
		std::string gridSetting;
		es_system_grid_size_setting(view(grid), &gridSetting, Utils::RustText::append);
		Settings::getInstance()->setString(getName() + ".gridSize", gridSetting);
	}

	return true;
}

Vector2f SystemData::getGridSizeOverride()
{
	return mGridSizeOverride;
}
