// Game launch flow.
//
// Validates the launch options, checks for missing BIOS files, then runs the
// launch animation and starts the emulator. The missing-BIOS check can run
// asynchronously so the UI stays responsive while the game list is visible.
#include "views/ViewController.h"

#include <utility>

#include "animations/Animation.h"
#include "animations/LambdaAnimation.h"
#include "animations/LaunchAnimation.h"
#include "animations/MoveCameraAnimation.h"
#include "guis/GuiMenu.h"
#include "views/gamelist/DetailedGameListView.h"
#include "views/gamelist/IGameListView.h"
#include "views/gamelist/GridGameListView.h"
#include "views/gamelist/VideoGameListView.h"
#include "views/gamelist/CarouselGameListView.h"
#include "views/SystemView.h"
#include "views/UIModeController.h"
#include "FileFilterIndex.h"
#include "Log.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiDetectDevice.h"
#include "SystemConf.h"
#include "AudioManager.h"
#include "FileSorts.h"
#include "CollectionSystemManager.h"
#include "guis/GuiImageViewer.h"
#include "guis/GuiRommDownload.h"
#include "guis/GuiRommSaves.h"
#include "guis/GuiRommBios.h"
#include "romm/RommBios.h"
#include "romm/RommCatalog.h"
#include "romm/RommSaves.h"
#include "ApiSystem.h"
#include "guis/GuiMsgBox.h"
#include "utils/ThreadPool.h"
#include <SDL3/SDL_timer.h>
#include "TextToSpeech.h"
#include "VolumeControl.h"
#include "guis/GuiNetPlay.h"
#include "Gamelist.h"

void ViewController::onFileChanged(FileData* file, FileChangeType change)
{
	std::string key = file->getFullPath();
	auto sourceSystem = file->getSourceFileData()->getSystem();

	auto it = mGameListViews.find(sourceSystem);
	if (it != mGameListViews.cend())
		it->second->onFileChanged(file, change);
	else
	{
		// System is in a group ?
		for (const auto& gameListView : mGameListViews)
		{
			if (gameListView.first->isGroupSystem() && gameListView.first->getRootFolder()->FindByPath(key))
			{
				gameListView.second->onFileChanged(file, change);
				break;
			}
		}
	}

	for (const auto& collection : CollectionSystemManager::get()->getAutoCollectionSystems())
	{
		auto cit = mGameListViews.find(collection.second.system);
		if (cit != mGameListViews.cend() && collection.second.system->getRootFolder()->FindByPath(key))
			cit->second->onFileChanged(file, change);
	}

	for (const auto& collection : CollectionSystemManager::get()->getCustomCollectionSystems())
	{
		auto cit = mGameListViews.find(collection.second.system);
		if (cit != mGameListViews.cend() && collection.second.system->getRootFolder()->FindByPath(key))
			cit->second->onFileChanged(file, change);
	}
}

bool ViewController::doLaunchGame(FileData* game, LaunchGameOptions options)
{
	if (mCurrentView)
		mCurrentView->onHide();

	// Silence TTS when launching a game
	TextToSpeech::getInstance()->say(" ");

	if (game->launchGame(mWindow, std::move(options)))
		if (game->getSourceFileData()->getSystemName() == "windows_installers")
			return true;

	return false;
}

bool ViewController::checkLaunchOptions(FileData* game, const LaunchGameOptions& options, Vector3f center, Vector2f targetSize)
{

	if (!game->isExtensionCompatible())
	{
		auto gui = new GuiMsgBox(mWindow, _("WARNING: THE EMULATOR/CORE CURRENTLY SET DOES NOT SUPPORT THIS GAME'S FILE FORMAT.\nDO YOU WANT TO LAUNCH IT ANYWAY?"), _("YES"), [this, game, options, center, targetSize]
		    { launch(game, options, center, targetSize, false); }, _("NO"), nullptr, ICON_ERROR);

		mWindow->pushGui(gui);
		return false;
	}

	return true;
}

std::shared_future<bool> ViewController::checkMissingBiosAsync(FileData* game)
{
	if (!Settings::getInstance()->getBool("CheckBiosesAtLaunch") || !ApiSystem::getInstance()->isScriptingSupported(ApiSystem::ScriptId::BIOSINFORMATION))
		return std::shared_future<bool>();

	auto sourceSystemName = game->getSourceFileData()->getSystem()->getName();
	auto systemName = game->getSystem()->getName();

	return std::async(std::launch::async, [sourceSystemName, systemName]
	    {
		auto bios = ApiSystem::getInstance()->getBiosInformations(sourceSystemName);
		auto it = std::find_if(bios.cbegin(), bios.cend(), [&systemName](const BiosSystem& x) { return x.name == systemName; });
		if (it == bios.cend())
			return false;

		return std::find_if(it->bios.cbegin(), it->bios.cend(), [](const BiosFile& x) { return x.status == "MISSING"; }) != it->bios.cend(); })
	    .share();
}

void ViewController::promptMissingBios(FileData* game, const LaunchGameOptions& options, Vector3f center, Vector2f targetSize)
{
	// Reset local coordinates before retrying the launch.
	center -= mCurrentView->getPosition();

	mWindow->pushGui(new GuiMsgBox(mWindow, _("WARNING: THE SYSTEM HAS MISSING BIOS FILE(S) AND THE GAME MAY NOT WORK CORRECTLY.\nDO YOU WANT TO LAUNCH IT ANYWAY?"), _("YES"), [this, game, options, center, targetSize]
	    { launch(game, options, center, targetSize, false); }, _("NO"), nullptr, ICON_ERROR));
}

// textures are dropped while a game runs and fade back in, so stay zoomed until the view is drawn again
