// Closing of the control center panel: the volume mixer is released, the window gives the screen
// back to the game (fullscreen is restored only when the panel changed it), and the game resumes.
#include "ControlCenter.h"
#include "ControlCenterInternal.h"

#include "Log.h"
#include "VolumeControl.h"
#include "Window.h"
#include "renderers/Renderer.h"

#include <SDL3/SDL.h>

using namespace ControlCenterDetail;

void ControlCenter::hide()
{
	const Uint64 hideStart = SDL_GetTicks();
	auto since = [hideStart]()
	{ return SDL_GetTicks() - hideStart; };

	// Resume the game first: the compositor steps below can block (SyncWindow, deinit),
	// and the player must not be left with a stopped game if they do.
	if (mPauseGame)
		mPauseGame(false);
	LOG(LogInfo) << "ControlCenter: hide +" << since() << " ms: game resumed";

	if (mUsingVolumeControl)
	{
		VolumeControl::getInstance()->deinit();
		mUsingVolumeControl = false;
	}

	SDL_Window* sdlWindow = Renderer::getSDLWindow();
	if (sdlWindow != nullptr)
	{
		SDL_SetWindowKeyboardGrab(sdlWindow, false);
		SDL_SetWindowMouseGrab(sdlWindow, false);
		SDL_SetWindowAlwaysOnTop(sdlWindow, false);

		if (!mWasFullscreen)
		{
			SDL_SetWindowFullscreen(sdlWindow, false);
			SDL_SetWindowSize(sdlWindow, mSavedW, mSavedH);
			SDL_SetWindowPosition(sdlWindow, mSavedX, mSavedY);
			SDL_SyncWindow(sdlWindow);
			Renderer::onScreenSizeChanged(mSavedW, mSavedH);
		}
		LOG(LogInfo) << "ControlCenter: hide +" << since() << " ms: window restored";

		// the game is underneath: hiding the panel gives it the screen back. Opacity is also set
		// to 0 because KWin sometimes keeps a hidden Xwayland window composited for a moment.
		SDL_SetWindowOpacity(sdlWindow, 0.0f);
		SDL_HideWindow(sdlWindow);
		setX11Mapped(sdlWindow, false);
		LOG(LogInfo) << "ControlCenter: hide +" << since() << " ms: window hidden";

		// Wayland applies the hide asynchronously. Give KWin a moment before the layer-shell
		// bezel is raised, otherwise it briefly covers a panel that is still on screen.
		SDL_SyncWindow(sdlWindow);
		const Uint64 until = SDL_GetTicks() + 100;
		while (SDL_GetTicks() < until)
		{
			SDL_PumpEvents();
			SDL_Delay(10);
		}
		LOG(LogInfo) << "ControlCenter: hide +" << since() << " ms: hide applied";

		// Give the game its place back: KWin does not reactivate it by itself, and an inactive
		// fullscreen game stays below the desktop panels and, for most emulators, ignores the pads.
		restoreGameWindow();

		if (mSetBezelVisible)
			mSetBezelVisible(true);
		LOG(LogInfo) << "ControlCenter: hide +" << since() << " ms: bezel shown";

		Renderer::setTransparentWindow(false);
		mWindow->setRenderOnlyTop(false);

		// free the fonts and textures again while the game runs
		mWindow->deinit(false);
		LOG(LogInfo) << "ControlCenter: hide +" << since() << " ms: renderer released";
	}
	else
	{
		restoreGameWindow();
		if (mSetBezelVisible)
			mSetBezelVisible(true);
	}

	mShowing = false;
	LOG(LogInfo) << "ControlCenter: hide +" << since() << " ms: done";
}

void ControlCenter::restoreGameWindow()
{
	if (mGameWindow == 0)
		return;

	x11SetKeepAbove(mGameWindow, false);
	x11Activate(mGameWindow);
	mGameWindow = 0;
}
