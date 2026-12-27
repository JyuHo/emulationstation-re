// Opening of the control center panel: the game keeps the screen, so ES raises a transparent
// always-on-top overlay, reloads its fonts and renderer, pauses the game once the overlay has the
// focus, and runs a short event loop until the panel closes. Then the window is restored.
#include "ControlCenter.h"
#include "ControlCenterInternal.h"

#include "InputManager.h"
#include "FileData.h"
#include "LocaleES.h"
#include "Log.h"
#include "SaveStateRepository.h"
#include "Settings.h"
#include "VolumeControl.h"
#include "Window.h"
#include "es_rust_panel_state.h"
#include "guis/GuiControlCenter.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <ios>
#include <string>
#include <vector>

using namespace ControlCenterDetail;

void ControlCenter::show()
{
	SDL_Window* sdlWindow = Renderer::getSDLWindow();
	if (sdlWindow == nullptr)
		return;

	mShowing = true;

	const char* videoDriver = SDL_GetCurrentVideoDriver();
	LOG(LogInfo) << "ControlCenter: opening panel (video driver " << (videoDriver != nullptr ? videoDriver : "unknown") << ")";

	// A standalone game can have an external bezel above the full-screen ES window. Hide it
	// before raising the panel, else the bezel art covers the sidebar.
	if (mSetBezelVisible)
		mSetBezelVisible(false);

	// The game is the active window until the panel shows up: remember it (X11 only) to keep it
	// above the desktop panels while the panel is open, and to give it the focus back afterwards.
	const unsigned long overlayWindow = x11Window(sdlWindow);
	mGameWindow = x11ActiveWindow();
	if (mGameWindow == overlayWindow)
		mGameWindow = 0;
	LOG(LogInfo) << "ControlCenter: game window 0x" << std::hex << mGameWindow << std::dec;

	// The game launch unloaded ES's fonts and textures. Reload them before building the panel,
	// without reinitialising the input manager the game still shares.
	mWindow->init(false, false);
	Renderer::setTransparentWindow(true);
	mWindow->setRenderOnlyTop(true);

	SDL_SetWindowOpacity(sdlWindow, 1.0f);
	SDL_ShowWindow(sdlWindow);
	SDL_RestoreWindow(sdlWindow);
	setX11Mapped(sdlWindow, true);

	// A fullscreen game stays above a normal always-on-top window in KWin. Take the fullscreen
	// layer while the panel is open, then give the game its screen back.
	mWasFullscreen = (SDL_GetWindowFlags(sdlWindow) & SDL_WINDOW_FULLSCREEN) != 0;
	LOG(LogInfo) << "ControlCenter: fullscreen was " << (mWasFullscreen ? "active" : "inactive");
	if (!mWasFullscreen)
	{
		SDL_GetWindowPosition(sdlWindow, &mSavedX, &mSavedY);
		SDL_GetWindowSize(sdlWindow, &mSavedW, &mSavedH);
	}

	// Only apply fullscreen when it was not already active. Re-applying it on KWin drops the
	// input focus; the game then stays above the panel (no control center, no KDE panel).
	if (!mWasFullscreen)
	{
		SDL_SetWindowFullscreen(sdlWindow, true);
		SDL_SyncWindow(sdlWindow);

		int overlayW = 0;
		int overlayH = 0;
		if (SDL_GetWindowSize(sdlWindow, &overlayW, &overlayH) && overlayW > 0 && overlayH > 0 &&
		    Renderer::onScreenSizeChanged(overlayW, overlayH))
			LOG(LogInfo) << "ControlCenter: overlay renderer is " << overlayW << "x" << overlayH;
	}

	// Do not call SDL_RestoreWindow() here: after the fullscreen request it can revert
	// the window to its previous windowed state and expose the desktop panel.
	// Once the game is no longer active, KWin moves it below the desktop panels, which then show
	// through the transparent overlay. Keep the game above them until the panel closes.
	x11SetKeepAbove(mGameWindow, true);

	SDL_SetWindowAlwaysOnTop(sdlWindow, true);
	SDL_RaiseWindow(sdlWindow);
	x11Activate(overlayWindow);
	SDL_SetWindowKeyboardGrab(sdlWindow, true);
	SDL_SetWindowMouseGrab(sdlWindow, true);

	// Wait for the compositor to activate the overlay before freezing the game. A stopped game
	// can leave the focus chain without an active window, and KWin then restacks the game above
	// the sidebar. Once ES has the focus, pausing the game keeps it from receiving menu inputs:
	// the loop below does it, when the buttons that opened the panel are released.
	bool focused = false;
	for (int i = 0; i < 25 && !focused; ++i)
	{
		focused = (SDL_GetWindowFlags(sdlWindow) & SDL_WINDOW_INPUT_FOCUS) != 0;
		if (!focused)
		{
			x11Activate(overlayWindow);
			SDL_PumpEvents();
			SDL_Delay(20);
		}
	}
	LOG(LogInfo) << "ControlCenter: input focus " << (focused ? "yes" : "no");

	// Prefer the system mixer of the desktop (PipeWire/PulseAudio) over ES's ALSA mixer: the
	// game owns the audio device, and the ES mixer is closed while it runs.
	const AudioBackend backend = detectAudioBackend();
	auto volumeControl = VolumeControl::getInstance();
	mUsingVolumeControl = backend == AudioBackend::None;
	if (mUsingVolumeControl)
		volumeControl->init();

	const bool volumeAvailable = backend != AudioBackend::None || volumeControl->isAvailable();
	const int volume = backend != AudioBackend::None ? systemVolume(backend) : volumeControl->getVolume();
	if (!volumeAvailable)
		LOG(LogWarning) << "ControlCenter: the audio mixer is not available";

	bool saveStatesAvailable = false;
	bool saveStatesCreatable = false;
	bool saveStatesViaHotkey = false;
	if (mGame != nullptr)
	{
		FileData* source = mGame->getSourceFileData();
		if (source != nullptr)
		{
			const std::string emulator = source->getEmulator();
			saveStatesViaHotkey = emulator == "libretro" || emulator == "retroarch" || emulator == "dolphin" ||
			    emulator == "duckstation" || emulator == "pcsx2" || emulator == "ppsspp";
			if (saveStatesViaHotkey)
			{
				saveStatesViaHotkey = std::any_of(mPads.cbegin(), mPads.cend(),
				    [](const Pad& pad)
				    { return pad.saveState.id >= 0; });
			}
			saveStatesAvailable = emulator == "melonds" || saveStatesViaHotkey || SaveStateRepository::isEnabled(source);
			saveStatesCreatable = emulator == "melonds";
		}
	}

	if (saveStatesAvailable)
		buildSaveStates();

	bool isPauseWanted = true;
	EsGamePause pause = {};
	auto followPause = [this, &isPauseWanted, &pause](int elapsed)
	{
		const EsPauseOrder order = es_game_pause_follow(&pause, isPauseWanted, isAnyButtonHeld(), elapsed);
		if (order != EsPauseOrder::Nothing && mPauseGame)
			mPauseGame(order == EsPauseOrder::Stop);
	};

	GuiControlCenter* gui = nullptr;
	GuiControlCenter::Actions actions;
	actions.volume = [backend, volumeControl, volumeAvailable](int value)
	{
		if (backend != AudioBackend::None)
			setSystemVolume(backend, value);
		else if (volumeAvailable)
			volumeControl->setVolume(value);
	};
	actions.quit = [this]
	{ mQuitRequested = true; };
	actions.loadState = [this](int index)
	{ loadSaveState(index); };
	actions.deleteState = [this, &gui, saveStatesAvailable](int index)
	{
		deleteSaveState(index);
		gui->setSaveStates(displaySaveStates(), saveStatesAvailable);
	};
	actions.createState = [this]
	{ createSaveState(); };

	// The emulator must run to receive its own Hotkey + Y chord.
	actions.waitForSave = [&isPauseWanted](bool waiting)
	{ isPauseWanted = !waiting; };

	const EsPanelOptions options = { volumeAvailable, saveStatesAvailable, saveStatesCreatable, saveStatesViaHotkey };
	gui = new GuiControlCenter(mWindow, mGame != nullptr ? mGame->getName() : "", options, volume, displaySaveStates(), actions);

	// The chord that opened the panel may still be in the event queue; the select release would
	// otherwise reach the new GUI and close it at once.
	SDL_Event pending;
	while (SDL_PollEvent(&pending))
	{
	}

	mWindow->pushGui(gui);
	Renderer::invalidateFrame();

	int lastTime = SDL_GetTicks();
	while (!gui->isClosed())
	{
		if (gui->isAwaitingSave() && saveStatePressed())
		{
			LOG(LogInfo) << "ControlCenter: emulator save hotkey pressed";
			SDL_Delay(1000);
			buildSaveStates();
			gui->finishSaveState(displaySaveStates(), saveStatesAvailable);
			isPauseWanted = true;

			// The save chord is also a normal Y press in the sidebar. Drop the events that were
			// queued while it was waiting, then wait for the buttons to be released.
			SDL_Event pending;
			while (SDL_PollEvent(&pending))
			{
			}
			for (int i = 0; i < 25 && saveStatePressed(); ++i)
			{
				SDL_PumpEvents();
				SDL_Delay(20);
			}
			while (SDL_PollEvent(&pending))
			{
			}
		}

		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			if (event.type == SDL_EVENT_QUIT)
			{
				gui->close();
				break;
			}

			InputManager::getInstance()->parseEvent(event, mWindow);
		}

		// Resume/B/Quit close the panel: do not render or swap one more frame after that.
		if (gui->isClosed())
			break;

		const int now = SDL_GetTicks();
		const int deltaTime = std::max(1, now - lastTime);
		lastTime = now;
		followPause(deltaTime);

		mWindow->update(deltaTime);
		mWindow->render();
		Renderer::swapBuffers();

		SDL_Delay(16);
	}

	LOG(LogInfo) << "ControlCenter: panel closed, leaving the event loop";

	mWindow->removeGui(gui);
	delete gui;

	hide();

	if (mPendingKeySlot > 0)
	{
		const int slot = mPendingKeySlot;
		mPendingKeySlot = 0;
		sendMelonDSState(slot);
	}

	if (mPendingSaveSlot > 0)
	{
		const int slot = mPendingSaveSlot;
		mPendingSaveSlot = 0;
		sendMelonDSSave(slot);
	}
}
