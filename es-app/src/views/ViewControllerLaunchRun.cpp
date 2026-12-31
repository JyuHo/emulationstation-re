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
#include "guis/GuiVideoViewer.h"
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
#include "es_rust_ui_views.h"
#include "views/ViewControllerLaunchHosts.h"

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
	ViewLaunchHosts::LaunchOptionsContext launchContext = { game, options };
	const EsRommSavesHost rommSavesHost = ViewLaunchHosts::rommSavesHost(launchContext);
	if (es_view_needs_romm_saves_check(&rommSavesHost))
	{
		GuiRommSaves::checkThenRun(mWindow, game, [this, game, options, center, targetSize, allowCheckLaunchOptions]
		    { launch(game, options, center, targetSize, allowCheckLaunchOptions); });
		return;
	}

	if (game->getSourceFileData()->getSystem()->hasPlatformId(PlatformIds::IMAGEVIEWER))
	{
		ViewLaunchHosts::ImageViewerContext viewerContext = { game };
		const EsViewerHost viewerHost = ViewLaunchHosts::imageViewerHost(viewerContext);
		switch (es_view_game_viewer(&viewerHost))
		{
		case EsGameViewerKind::Video:
			GuiVideoViewer::playVideo(mWindow, game->getPath());
			break;
		case EsGameViewerKind::Pdf:
			GuiImageViewer::showPdf(mWindow, game->getPath());
			break;
		case EsGameViewerKind::Images:
		{
			std::vector<std::string> images;
			for (auto* sibling : game->getParent()->getChildrenListToDisplay())
				images.push_back(sibling->getImagePath());
			GuiImageViewer::showImages(mWindow, images, game->getImagePath());
			break;
		}
		case EsGameViewerKind::None:
			break;
		}
		return;
	}

	const EsNetplayHost netplayHost = ViewLaunchHosts::netplayHost(launchContext);
	options.netPlayMode = es_view_netplay_mode(&netplayHost, options.netPlayMode);

	// runs during the launch transition
	std::shared_future<bool> missingBios;
	if (allowCheckLaunchOptions)
		missingBios = checkMissingBiosAsync(game);

	leaveForGame({ game, std::move(options), center, targetSize, missingBios });
}
