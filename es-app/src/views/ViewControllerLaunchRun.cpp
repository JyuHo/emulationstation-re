// Game launch flow.
//
// Validates launch options, checks BIOS files and starts the emulator.
#include "views/ViewController.h"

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
#include "GameVersions.h"

static const int RETURN_HOLD = 250;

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
	if (Romm::RommSaves::isEnabled() && options.saveStateInfo == nullptr && options.challenge == nullptr &&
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

	if (options.challenge != nullptr || !SystemConf::getInstance()->getBool("global.netplay") || ApiSystem::getInstance()->getIpAddress() == "NOT CONNECTED" || !game->isNetplaySupported())
		options.netPlayMode = DISABLED;
	else if (options.netPlayMode == DISABLED && Settings::getInstance()->getBool("NetPlayAutomaticallyCreateLobby"))
		options.netPlayMode = SERVER;

	// runs during the launch transition
	std::shared_future<bool> missingBios;
	if (allowCheckLaunchOptions)
		missingBios = checkMissingBiosAsync(game);

	// stop zooming once the game art fills the screen, keeping its aspect ratio
	float zoom = 1.0f;
	if (targetSize.x() > 0 && targetSize.y() > 0)
		zoom = Math::clamp(Math::min(Renderer::getScreenWidth() / targetSize.x(), Renderer::getScreenHeight() / targetSize.y()), 1.0f, 4.25f);

	Transform4x4f origCamera = mCamera;
	origCamera.translation() = -mCurrentView->getPosition();

	center += mCurrentView->getPosition();
	stopAnimation(1);                    // make sure the fade in isn't still playing
	mWindow->stopNotificationPopups();   // make sure we disable any existing info popup
	mLockInput = true;

	GuiComponent::isLaunchTransitionRunning = true;

	std::string transition_style = Settings::GameTransitionStyle();
	if (transition_style.empty() || transition_style == "auto")
		transition_style = Settings::TransitionStyle();

	if (Settings::PowerSaverMode() == "instant")
		transition_style = "instant";

	if (transition_style == "auto")
		transition_style = "fast slide";

	if (Settings::PowerSaverMode() == "instant")
		transition_style = "instant";

	if (transition_style == "fade & slide")
		transition_style = "slide";

	bool keepSplash = true;
	// the slide ends zoomed on the game art, which stays on screen until the emulator covers it
	keepSplash = (transition_style != "slide" && transition_style != "fast slide") || zoom <= 1.0f;
	if (!Settings::getInstance()->getBool("HideWindow") && keepSplash)
		mWindow->setCustomSplashScreen(game->getImagePath(), game->getName(), game);

	// Workaround, the grid scale has problems when sliding giving bad effects
	// if (transition_style == "slide" && mCurrentView->isKindOf<GridGameListView>())
	// transition_style = "fade";

	if (transition_style == "fade" || transition_style == "fast fade")
	{
		int fadeDuration = (transition_style == "fast fade") ? 400 : 800;   // Halve the duration for fast fade
		// fade out, launch game, fade back in
		auto fadeFunc = [this](float t)
		{ mFadeOpacity = Math::lerp(0.0f, 1.0f, t); };

		setAnimation(new LambdaAnimation(fadeFunc, fadeDuration), 0, [this, game, fadeFunc, options, center, targetSize, missingBios]
		    {
			if (missingBios.valid() && missingBios.get())
			{
				setAnimation(new LambdaAnimation(fadeFunc, 800), 0, [this, game, options, center, targetSize] { GuiComponent::isLaunchTransitionRunning = false; mLockInput = false; mWindow->closeSplashScreen(); promptMissingBios(game, options, center, targetSize); }, true, 3);
				return;
			}

			if (doLaunchGame(game, options))
			{
				GuiComponent::isLaunchTransitionRunning = false;

				Window* w = mWindow;
				mWindow->postToUiThread([w]() { reloadAllGames(w, false); });
			}
			else
			{
				setAnimation(new LambdaAnimation(fadeFunc, 800), 0, [this] { GuiComponent::isLaunchTransitionRunning = false; mLockInput = false; mWindow->closeSplashScreen(); }, true, 3);
				this->onFileChanged(game, FILE_METADATA_CHANGED);
			} });
	}
	else if (transition_style == "slide" || transition_style == "fast slide")
	{
		int slideDuration = (transition_style == "fast slide") ? 750 : 1500;   // Halve the duration for fast slide
		// move camera to zoom in on center + fade out, launch game, come back in
		setAnimation(new LaunchAnimation(mCamera, mFadeOpacity, center, slideDuration, zoom), 0, [this, origCamera, center, targetSize, zoom, game, options, missingBios]
		    {			
			if (missingBios.valid() && missingBios.get())
			{
				setAnimation(new LaunchAnimation(mCamera, origCamera, mFadeOpacity, center, 600, zoom), 0, [this, game, options, center, targetSize] { GuiComponent::isLaunchTransitionRunning = false; mLockInput = false; mWindow->closeSplashScreen(); promptMissingBios(game, options, center, targetSize); }, true, 3);
				return;
			}

			if (doLaunchGame(game, options))
			{
				GuiComponent::isLaunchTransitionRunning = false;

				Window* w = mWindow;
				mWindow->postToUiThread([w]() { reloadAllGames(w, false); });
			}
			else
			{
				setAnimation(new LaunchAnimation(mCamera, origCamera, mFadeOpacity, center, 600, zoom), RETURN_HOLD, [this] { GuiComponent::isLaunchTransitionRunning = false; mLockInput = false; mWindow->closeSplashScreen(); }, true, 3);
				this->onFileChanged(game, FILE_METADATA_CHANGED);
			} });
	}
	else   // instant
	{
		setAnimation(new LaunchAnimation(mCamera, mFadeOpacity, center, 10, zoom), 0, [this, origCamera, center, targetSize, zoom, game, options, missingBios]
		    {			
			if (missingBios.valid() && missingBios.get())
			{
				setAnimation(new LaunchAnimation(mCamera, origCamera, mFadeOpacity, center, 10, zoom), 0, [this, game, options, center, targetSize] { GuiComponent::isLaunchTransitionRunning = false; mLockInput = false; mWindow->closeSplashScreen(); promptMissingBios(game, options, center, targetSize); }, true, 3);
				return;
			}

			if (doLaunchGame(game, options))
			{
				GuiComponent::isLaunchTransitionRunning = false;

				Window* w = mWindow;
				mWindow->postToUiThread([w]() { reloadAllGames(w, false); });
			}
			else
			{
				setAnimation(new LaunchAnimation(mCamera, origCamera, mFadeOpacity, center, 10, zoom), 0, [this] { GuiComponent::isLaunchTransitionRunning = false; mLockInput = false; mWindow->closeSplashScreen(); }, true, 3);
				this->onFileChanged(game, FILE_METADATA_CHANGED);
			} });
	}

	mWindow->normalizeNextUpdate();   // Ensure the beginning of the animation plays
}
