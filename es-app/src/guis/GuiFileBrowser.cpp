#include "guis/GuiFileBrowser.h"

// File browser dialog used by the settings screens to pick a file or a directory. It lists the
// sub folders first, then the files matching the requested kinds (images, videos, manuals or any
// file), and remembers the last visited folder. Selecting an entry returns its absolute path to
// the callback; the reset and start buttons return an empty path so the caller can clear the
// setting. Drives, hidden entries and shortcuts are handled while the list is built, and the
// current folder is shown as the subtitle with ".." navigating to its parent.

#include "ApiSystem.h"
#include "components/OptionListComponent.h"
#include "guis/GuiSettings.h"
#include "views/ViewController.h"
#include "components/ComponentGrid.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "components/MultiLineMenuEntry.h"
#include "GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include <cstring>
#include <set>
#include <utility>
#include <vector>
#include "SystemConf.h"
#include "Paths.h"
#include "es_rust_games_folder.h"
#include "es_rust_views.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#define WINDOW_WIDTH (float)Math::max((int)Renderer::getScreenHeight(), (int)(Renderer::getScreenWidth() * 0.65f))

#define DRIVE_ICON		_U("\uF0A0 ")
#define FOLDER_ICON		_U("\uF07C ")
#define IMAGE_ICON		_U("\uF03E ")
#define VIDEO_ICON		_U("\uF03D ")
#define DOCUMENT_ICON	_U("\uF02D ")

// What can be chosen in the folder, in the order of the list. chosen: the extensions of the other files, all if it is empty
static std::vector<std::pair<Utils::FileSystem::FileInfo, EsBrowserKind>> listFiles(const std::string& folder, GuiFileBrowser::FileTypes types, const std::set<std::string>& chosen)
{
	struct Lists
	{
		std::vector<Utils::FileSystem::FileInfo> files;
		std::vector<std::pair<Utils::FileSystem::FileInfo, EsBrowserKind>> shown;
	};

	const auto content = Utils::FileSystem::getDirectoryFiles(folder);
	Lists lists = { { content.cbegin(), content.cend() }, {} };
	std::vector<std::string> drives;
	if (folder.empty())   // above the root of a disk
		es_drives(&drives, Utils::RustText::addItem);
	for (const std::string& drive : drives)
		lists.files.push_back({ drive, false, true });

	std::vector<EsBrowserFile> files;
	for (const auto& file : lists.files)
		files.push_back({ Utils::RustText::view(file.path), file.directory, file.hidden });

	std::vector<EsText> extensions;
	for (const auto& extension : chosen)
		extensions.push_back(Utils::RustText::view(extension));

	es_browser_entries({ files.data(), files.size() }, static_cast<uint8_t>(types), { extensions.data(), extensions.size() }, &lists, [](void* out, size_t place, EsBrowserKind kind)
	    {
			auto* lists = static_cast<Lists*>(out);
			lists->shown.emplace_back(lists->files[place], kind); });
	return lists.shown;
}

GuiFileBrowser::GuiFileBrowser(Window* window, const std::string& startPath, const std::string& selectedFile, FileTypes types, const std::function<void(const std::string&)>& okCallback, const std::string& title, const std::set<std::string>& extensions)
    : GuiComponent(window), mMenu(window, title.empty() ? _("FILE BROWSER") : title)
{
	setTag("popup");

	mTypes = types;
	mExtensions = extensions;
	mSelectedFile = Utils::FileSystem::getCanonicalPath(selectedFile);
	mOkCallback = okCallback;

	addChild(&mMenu);

	if (mOkCallback != nullptr)
	{
		mMenu.addButton(_("RESET"), "back", [&]
		{
			onOk("");			
		});
	}

    mMenu.addButton(_("BACK"), "back", [&] { delete this; });

	if (startPath.empty() || !Utils::FileSystem::isDirectory(startPath))
	{
		mCurrentPath = Settings::getInstance()->getString("LastFileBrowserFolder");
		if (mCurrentPath.empty() || !Utils::FileSystem::isDirectory(mCurrentPath))
			mCurrentPath = Paths::getScreenShotPath();

		navigateTo(mCurrentPath);
	}
	else
		navigateTo(startPath);
}

void GuiFileBrowser::navigateTo(const std::string& path)
{
	mCurrentPath = path;

	mMenu.clear();
	mMenu.setSubTitle(mCurrentPath);

	if (mCurrentPath != "\\" && mCurrentPath != "/" && !mCurrentPath.empty())
	{
		mMenu.addEntry(FOLDER_ICON + std::string(".."), false, [this]()
		{
			navigateTo(Utils::FileSystem::getParent(mCurrentPath));
		});
	}

	for (const auto& [file, kind] : listFiles(mCurrentPath, mTypes, mExtensions))
	{
		static const std::string ICONS[] = { DRIVE_ICON, FOLDER_ICON, IMAGE_ICON, VIDEO_ICON, DOCUMENT_ICON };
		const std::string name = Utils::FileSystem::getFileName(file.path);
		const bool isSelected = mSelectedFile == file.path && (!file.directory || mTypes == FileTypes::DIRECTORY);

		std::function<void()> open = [this, path = file.path]()
		{ onOk(path); };
		if (file.directory)
			open = [this, path = file.path]()
			{ navigateTo(path); };

		mMenu.addEntry(ICONS[kind] + name, false, open, "", isSelected, false, file.path, false);
	}

	centerWindow();	
}

void GuiFileBrowser::centerWindow()
{
	if (Renderer::ScreenSettings::fullScreenMenus())
		mMenu.setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	else
	{
		mMenu.setSize(mMenu.getSize().x(), Renderer::getScreenHeight() * 0.875f);
		mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2);
	}
}

bool GuiFileBrowser::input(InputConfig* config, Input input)
{
	if (GuiComponent::input(config, input))
		return true;

	if (config->isMappedTo("y", input) && input.value)
	{
		if (mCurrentPath != "\\" && mCurrentPath != "/" && !mCurrentPath.empty())
			navigateTo(Utils::FileSystem::getParent(mCurrentPath));

		return true;
	}

	if (input.value != 0 && (config->isMappedLike("left", input) || config->isMappedLike("right", input)))
	{
		mMenu.setCursorToButtons();
		return true;
	}

	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
	{
		delete this;
		return true;
	}

	if (config->isMappedTo("start", input) && input.value != 0)
	{		
		if (mMenu.size() && mOkCallback != nullptr)
		{
			auto path = mMenu.getSelected();

			if (mTypes == FileTypes::DIRECTORY && path.empty())
				onOk(mCurrentPath);				
			else if (!path.empty() && (mTypes == FileTypes::DIRECTORY || !Utils::FileSystem::isDirectory(path)))
				onOk(path);
		}

		return true;		
	}

	if (config->isMappedTo("x", input) && input.value && mOkCallback != nullptr)
	{
		onOk("");		
		return true;
	}
	
	if (config->isMappedTo("select", input))
	{
		navigateTo(Paths::getScreenShotPath());
		return true;
	}

	return false;
}

std::vector<HelpPrompt> GuiFileBrowser::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mMenu.getHelpPrompts();
	
	if (mOkCallback != nullptr)
		prompts.push_back(HelpPrompt("x", _("RESET")));

	prompts.push_back(HelpPrompt(BUTTON_BACK, _("CLOSE")));
	prompts.push_back(HelpPrompt("y", _("PARENT FOLDER")));
	prompts.push_back(HelpPrompt("select", _("SCREENSHOTS FOLDER")));
	prompts.push_back(HelpPrompt("start", _("SELECT")));

	return prompts;
}

void GuiFileBrowser::onOk(const std::string& path)
{
	if (Utils::FileSystem::isDirectory(mCurrentPath) && Settings::getInstance()->setString("LastFileBrowserFolder", mCurrentPath))
		Settings::getInstance()->saveFile();

	if (mOkCallback)
		mOkCallback(path);

	delete this;
}