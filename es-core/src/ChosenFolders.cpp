#include "ChosenFolders.h"

#include "Paths.h"
#include "Settings.h"
#include "es_rust_games_folder.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <map>
#include <string>

static std::map<std::string, std::string*> folders()
{
	return {
		{ "RomsFolder", &Paths::getChosenRomsPath() },
		{ "BiosFolder", &Paths::getBiosPath() },
		{ "SavesFolder", &Paths::getSavesPath() },
		{ "ScreenshotsFolder", &Paths::getScreenShotPath() },
	};
}

void ChosenFolders::use()
{
	for (const auto& [setting, path] : folders())
	{
		const std::string written = Settings::getInstance()->getString(setting);
		if (written.empty())
			continue;

		*path = Utils::FileSystem::getGenericPath(Utils::FileSystem::resolveRelativePath(written, "", true));
		// The place of a disk that is absent is often an empty folder
		const bool isReady = setting == "RomsFolder" ? es_folder_has_something(Utils::RustText::view(*path)) : Utils::FileSystem::isDirectory(*path);
		if (!isReady)
			Paths::getAbsentFolders().push_back(*path);
	}
}

void ChosenFolders::forgetAbsent()
{
	for (const auto& [setting, path] : folders())
		if (Paths::isAbsent(*path))
			Settings::getInstance()->setString(setting, "");
	Settings::getInstance()->saveFile();
}
