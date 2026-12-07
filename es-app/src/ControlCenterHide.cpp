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

		// the game is underneath: hiding the panel gives it the screen back. Opacity is also set
		// to 0 because KWin sometimes keeps a hidden Xwayland window composited for a moment.
		SDL_SetWindowOpacity(sdlWindow, 0.0f);
		SDL_HideWindow(sdlWindow);
		setX11Mapped(sdlWindow, false);

		Renderer::setTransparentWindow(false);
		mWindow->setRenderOnlyTop(false);

		// free the fonts and textures again while the game runs
		mWindow->deinit(false);
	}

	if (mPauseGame)
		mPauseGame(false);

	if (mSetBezelVisible)
		mSetBezelVisible(true);

	mShowing = false;
}
