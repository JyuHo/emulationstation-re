#include "guis/GuiMenuInternal.h"

#include "Paths.h"
#include "es_rust_ui_final_guards.h"
#include "guis/GuiFileBrowser.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <array>

namespace
{
	struct Folder
	{
		std::string label;
		std::string setting;
		std::string path;   // where it is now
	};

	// `path` is empty for the usual folder
	void choose(Window* window, const Folder& folder, const std::string& path)
	{
		// ES then knows that this folder is not the empty place of an absent disk
		if (folder.setting == "RomsFolder" && !path.empty() && Utils::FileSystem::getDirContent(path).empty())
			Paths::installDefaultGames(path);

		// ~ for the home folder: with ES on Windows, it is the folder of ES, that can be moved
		const std::string home = Paths::getHomePath() + "/";
		std::string setting;
		es_folder_setting(Utils::RustText::view(path), Utils::RustText::view(home), &setting, Utils::RustText::append);

		if (!Settings::getInstance()->setString(folder.setting, setting))
			return;
		Settings::getInstance()->saveFile();
		window->pushGui(new GuiMsgBox(window, _("EmulationStation does not move your files: do it yourself if you need them there.\nIt uses the new folder once it is started again. Restart it now?"), _("YES"), []
		    { Utils::Platform::quitES(Utils::Platform::QuitMode::RESTART); }, _("NO"), nullptr));
	}
}   // namespace

void GuiMenuPages::openFolderSettings(const std::function<void()>& onClose)
{
	Window* window = mWindow;
	auto s = new GuiSettings(window, _("FOLDERS").c_str());
	const std::array<Folder, 4> folders = { {
		{ _("GAMES"), "RomsFolder", Paths::getRomsPath() },
		{ _("BIOS"), "BiosFolder", Paths::getBiosPath() },
		{ _("SAVES"), "SavesFolder", Paths::getSavesPath() },
		{ _("SCREENSHOTS"), "ScreenshotsFolder", Paths::getScreenShotPath() },
	} };
	for (const Folder& folder : folders)
		s->addWithDescription(folder.label, Utils::FileSystem::getPreferredPath(folder.path), nullptr, [window, folder]
		    { window->pushGui(new GuiFileBrowser(window, folder.path, folder.path, GuiFileBrowser::DIRECTORY, [window, folder](const std::string& path)
			      { choose(window, folder, path); }, folder.label)); });

	s->onFinalize(onClose);
	window->pushGui(s);
}
