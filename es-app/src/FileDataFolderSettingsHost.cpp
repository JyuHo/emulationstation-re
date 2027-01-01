// The settings callbacks of the folder display host: the hidden files, the hidden extensions and
// the view mode of a system.
#include "FileDataFolderRustHost.h"

#include "Settings.h"
#include "SystemData.h"
#include "views/UIModeController.h"

namespace FileDataFolderHost
{
	void systemShowHidden(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = static_cast<SystemData*>(system);
		if (data != nullptr)
			appendText(Settings::getInstance()->getString(data->getName() + ".ShowHiddenFiles"), out, append);
	}

	void systemHiddenExtensions(void*, void* system, void* out, EsAppend append)
	{
		SystemData* data = static_cast<SystemData*>(system);
		if (data != nullptr)
			appendText(Settings::getInstance()->getString(data->getName() + ".HiddenExt"), out, append);
	}

	bool systemShowFavoritesFirst(void*, void* system)
	{
		SystemData* data = static_cast<SystemData*>(system);
		return data != nullptr && data->getShowFavoritesFirst();
	}

	bool settingShowHiddenFiles(void*)
	{
		return Settings::ShowHiddenFiles();
	}

	bool settingForceDisableFilters(void*)
	{
		return Settings::getInstance()->getBool("ForceDisableFilters");
	}

	bool settingShowFoldersFirst(void*)
	{
		return Settings::ShowFoldersFirst();
	}

	bool uiModeIsKiosk(void*)
	{
		UIModeController* controller = UIModeController::getInstance();
		return controller != nullptr && controller->isUIModeKiosk();
	}

	bool uiModeIsKid(void*)
	{
		UIModeController* controller = UIModeController::getInstance();
		return controller != nullptr && controller->isUIModeKid();
	}
}   // namespace FileDataFolderHost
