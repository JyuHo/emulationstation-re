// Game launch flow.
//
// Validates launch options, checks BIOS files and starts the emulator.
#include "views/ViewController.h"

#include "animations/Animation.h"
#include "animations/LambdaAnimation.h"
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
#include "GameVersions.h"

void ViewController::launch(FileData* game, LaunchGameOptions options, Vector3f center, Vector2f targetSize, bool allowCheckLaunchOptions)
{
	// Parent / clone group: its default version, or the version list when the option asks for it
	if (allowCheckLaunchOptions && launchGroupVersion(game, options, center, targetSize))
		return;

	if (targetSize.x() <= 0 || targetSize.y() <= 0)
	{
		auto view = dynamic_cast<IGameListView*>(mCurrentView.get());
		auto cursor = view != nullptr ? view->getCursor() : nullptr;
		if (cursor != nullptr && GameVersions::isEntryOf(cursor, game))
			center = view->getLaunchTarget(&targetSize);
	}

	if (allowCheckLaunchOptions && !checkLaunchOptions(game, options, center, targetSize))
		return;

	if (game->getType() != GAME)
	{
		LOG(LogError) << "tried to launch something that isn't a game";
		return;
	}

	if (game->isRemote())
	{
		GuiRommDownload::downloadThenRun(mWindow, game, [this, game, options, center, targetSize, allowCheckLaunchOptions]
		    { launch(game, options, center, targetSize, allowCheckLaunchOptions); });
		return;
	}

	// RomM firmware: missing BIOS files available on the server are downloaded before ES checks them
	if (allowCheckLaunchOptions && Romm::shouldCheckBiosAtLaunch(game))
	{
		GuiRommBios::checkThenRun(mWindow, game, [this, game, options, center, targetSize, allowCheckLaunchOptions]
		    { launch(game, options, center, targetSize, allowCheckLaunchOptions); });
		return;
	}

	// RomM saves and save states: fetch the latest before the game starts
	if (Romm::RommSaves::isEnabled() && options.saveStateInfo == nullptr && !options.isLocked() &&
	    Romm::RommCatalog::getRomId(game->getPath()) > 0 &&
	    !Romm::RommSaves::consumeChecked(game->getPath()))
	{
		GuiRommSaves::checkThenRun(mWindow, game, [this, game, options, center, targetSize, allowCheckLaunchOptions]
		    { launch(game, options, center, targetSize, allowCheckLaunchOptions); });
		return;
	}

	if (game->getSourceFileData()->getSystem()->hasPlatformId(PlatformIds::IMAGEVIEWER))
	{
		auto ext = Utils::String::toLower(Utils::FileSystem::getExtension(game->getPath()));

		if (Utils::FileSystem::isVideo(game->getPath()))
			GuiVideoViewer::playVideo(mWindow, game->getPath());
		else if (ext == ".pdf")
			GuiImageViewer::showPdf(mWindow, game->getPath());
		else if (ext == ".cbz")
			GuiImageViewer::showCbz(mWindow, game->getPath());
		else if (!Utils::FileSystem::isAudio(game->getPath()))
		{
			auto gameImage = game->getImagePath();
			if (Utils::FileSystem::exists(gameImage))
			{
				auto imgViewer = new GuiImageViewer(mWindow);

				for (auto sibling : game->getParent()->getChildrenListToDisplay())
					imgViewer->add(sibling->getImagePath());

				imgViewer->setCursor(gameImage);
				mWindow->pushGui(imgViewer);
			}
		}
		return;
	}

	if (options.isLocked() || !SystemConf::getInstance()->getBool("global.netplay") || ApiSystem::getInstance()->getIpAddress() == "NOT CONNECTED" || !game->isNetplaySupported())
		options.netPlayMode = DISABLED;
	else if (options.netPlayMode == DISABLED && Settings::getInstance()->getBool("NetPlayAutomaticallyCreateLobby"))
		options.netPlayMode = SERVER;

	// runs during the launch transition
	std::shared_future<bool> missingBios;
	if (allowCheckLaunchOptions)
		missingBios = checkMissingBiosAsync(game);

	leaveForGame({ game, std::move(options), center, targetSize, missingBios });
}
