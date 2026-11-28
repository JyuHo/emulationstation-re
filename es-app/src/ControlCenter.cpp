#include "ControlCenter.h"

#include "FileData.h"
#include "InputManager.h"
#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "SaveState.h"
#include "SaveStateRepository.h"
#include "Settings.h"
#include "SystemData.h"
#include "VolumeControl.h"
#include "guis/GuiControlCenter.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/TimeUtil.h"

#include <SDL3/SDL.h>

#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>

using es::launcher::Controller;
using es::launcher::InputBinding;

namespace
{
	bool sameInput(const InputBinding& a, const InputBinding& b)
	{
		return a.type == b.type && a.id == b.id && a.value == b.value;
	}

	bool isPressed(SDL_Joystick* joystick, const InputBinding& input)
	{
		switch (input.type)
		{
		case InputBinding::Type::Button:
			return SDL_GetJoystickButton(joystick, input.id);
		case InputBinding::Type::Hat:
			return (SDL_GetJoystickHat(joystick, input.id) & static_cast<unsigned>(input.value)) != 0;
		case InputBinding::Type::Axis:
		{
			const int value = SDL_GetJoystickAxis(joystick, input.id);
			return input.value < 0 ? value < -16000 : value > 16000;
		}
		case InputBinding::Type::Key:
			break;
		}

		return false;
	}

	// The SDL joystick of a pad ES configured: by device path, else by GUID and index.
	SDL_JoystickID findJoystick(const Controller& pad, const SDL_JoystickID* ids, int count)
	{
		for (int i = 0; i < count; ++i)
		{
			const char* path = SDL_GetJoystickPathForID(ids[i]);
			if (path != nullptr && !pad.devicePath.empty() && pad.devicePath == path)
				return ids[i];
		}

		for (int i = 0; i < count; ++i)
		{
			char guid[40];
			SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[i]), guid, sizeof(guid));
			if (pad.guid == guid && (pad.deviceIndex == i || pad.deviceIndex < 0))
				return ids[i];
		}

		return 0;
	}

	enum class AudioBackend
	{
		None,
		Wpctl,
		Pactl,
		Amixer
	};

	std::string capture(const std::string& command)
	{
		std::string result;
		FILE* pipe = popen(command.c_str(), "r");   // NOLINT(bugprone-command-processor): fixed commands, only the volume number is added
		if (pipe == nullptr)
			return result;

		char buffer[256];
		while (fgets(buffer, sizeof(buffer), pipe) != nullptr)
			result += buffer;

		pclose(pipe);
		return result;
	}

	AudioBackend detectAudioBackend()
	{
		if (capture("wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null").find("Volume:") != std::string::npos)
			return AudioBackend::Wpctl;
		if (capture("pactl get-sink-volume @DEFAULT_SINK@ 2>/dev/null").find('%') != std::string::npos)
			return AudioBackend::Pactl;
		if (capture("amixer get Master 2>/dev/null").find('%') != std::string::npos)
			return AudioBackend::Amixer;

		return AudioBackend::None;
	}

	int percentIn(const std::string& text)
	{
		const size_t percent = text.find('%');
		if (percent == std::string::npos)
			return 0;

		size_t start = percent;
		while (start > 0 && std::isdigit(static_cast<unsigned char>(text[start - 1])))
			--start;

		return start < percent ? static_cast<int>(std::strtol(text.substr(start, percent - start).c_str(), nullptr, 10)) : 0;
	}

	int systemVolume(AudioBackend backend)
	{
		if (backend == AudioBackend::Wpctl)
		{
			const std::string text = capture("wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null");
			const size_t value = text.find("Volume:");
			if (value != std::string::npos)
				return static_cast<int>(std::lround(std::strtof(text.c_str() + value + 7, nullptr) * 100.0f));

			return 0;
		}

		if (backend == AudioBackend::Pactl)
			return percentIn(capture("pactl get-sink-volume @DEFAULT_SINK@ 2>/dev/null"));

		if (backend == AudioBackend::Amixer)
			return percentIn(capture("amixer get Master 2>/dev/null"));

		return 0;
	}

	void setSystemVolume(AudioBackend backend, int volume)
	{
		volume = std::clamp(volume, 0, 100);
		const std::string percent = std::to_string(volume) + "%";

		switch (backend)
		{
		case AudioBackend::Wpctl:
			capture("wpctl set-volume @DEFAULT_AUDIO_SINK@ " + percent + " 2>/dev/null");
			break;
		case AudioBackend::Pactl:
			capture("pactl set-sink-volume @DEFAULT_SINK@ " + percent + " 2>/dev/null");
			break;
		case AudioBackend::Amixer:
			capture("amixer sset Master " + percent + " 2>/dev/null");
			break;
		default:
			break;
		}
	}

	// A short-lived uinput keyboard for melonDS, whose save states can only be loaded with F1-F8
	// (it has no command-line option for a state file). The card is hidden before it is used, so
	// the keys reach the game.
	class UinputKeyboard
	{
	  public:
		~UinputKeyboard()
		{
			if (mFd >= 0)
			{
				ioctl(mFd, UI_DEV_DESTROY);
				close(mFd);
			}
		}

		bool open()
		{
			mFd = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK);
			if (mFd < 0)
			{
				LOG(LogWarning) << "ControlCenter: cannot open /dev/uinput to load the state: " << std::strerror(errno);
				return false;
			}

			if (ioctl(mFd, UI_SET_EVBIT, EV_KEY) < 0)
			{
				LOG(LogWarning) << "ControlCenter: cannot enable keyboard events: " << std::strerror(errno);
				return false;
			}

			for (int key = KEY_F1; key <= KEY_F8; ++key)
				ioctl(mFd, UI_SET_KEYBIT, key);

			uinput_setup setup;
			std::memset(&setup, 0, sizeof(setup));
			std::snprintf(setup.name, UINPUT_MAX_NAME_SIZE, "EmulationStation-RE ControlCenter");
			setup.id.bustype = BUS_USB;
			setup.id.vendor = 0x1209;
			setup.id.product = 0x0003;
			setup.id.version = 1;

			if (ioctl(mFd, UI_DEV_SETUP, &setup) < 0 || ioctl(mFd, UI_DEV_CREATE) < 0)
			{
				LOG(LogWarning) << "ControlCenter: cannot create the virtual keyboard: " << std::strerror(errno);
				return false;
			}

			usleep(100000);
			return true;
		}

		void press(int code)
		{
			if (mFd < 0)
				return;

			auto send = [this, code](int value)
			{
				input_event event;
				std::memset(&event, 0, sizeof(event));
				event.type = EV_KEY;
				event.code = code;
				event.value = value;
				write(mFd, &event, sizeof(event));

				std::memset(&event, 0, sizeof(event));
				event.type = EV_SYN;
				event.code = SYN_REPORT;
				write(mFd, &event, sizeof(event));
			};

			send(1);
			usleep(30000);
			send(0);
		}

	  private:
		int mFd = -1;
	};
}   // namespace

ControlCenter::ControlCenter(Window* window, FileData* game, const std::vector<Controller>& controllers)
    : mWindow(window), mGame(game)
{
	// The emulator has the focus, not ES: SDL still has to deliver the pad events.
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
	if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK))
	{
		LOG(LogWarning) << "ControlCenter: cannot open the pads: " << SDL_GetError();
		return;
	}
	mInitialized = true;

	const std::string actionName = Settings::getInstance()->getString("ControlCenterHotkey");
	int count = 0;
	SDL_JoystickID* ids = SDL_GetJoysticks(&count);

	for (const Controller& pad : controllers)
	{
		const InputBinding* hotkey = pad.find("hotkey");
		const InputBinding* action = pad.find(actionName);
		if (hotkey == nullptr || action == nullptr || sameInput(*hotkey, *action))
			continue;
		if (hotkey->type == InputBinding::Type::Key || action->type == InputBinding::Type::Key)
			continue;

		SDL_JoystickID id = ids != nullptr ? findJoystick(pad, ids, count) : 0;
		SDL_Joystick* joystick = id != 0 ? SDL_OpenJoystick(id) : nullptr;
		if (joystick == nullptr)
			continue;

		mPads.push_back({ joystick, *hotkey, *action });
	}

	SDL_free(ids);

	if (mPads.empty())
		LOG(LogWarning) << "ControlCenter: no pad with hotkey + " << actionName << ", disabled";
	else
		LOG(LogInfo) << "ControlCenter: watching " << mPads.size() << " pad(s), hotkey + " << actionName;
}

ControlCenter::~ControlCenter()
{
	for (const Pad& pad : mPads)
		SDL_CloseJoystick(pad.joystick);

	if (mInitialized)
		SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
}

bool ControlCenter::hotkeyPressed()
{
	if (mPads.empty())
		return false;

	SDL_UpdateJoysticks();

	bool pressed = false;
	for (const Pad& pad : mPads)
		pressed = pressed || (isPressed(pad.joystick, pad.hotkey) && isPressed(pad.joystick, pad.action));

	return pressed;
}

void ControlCenter::poll()
{
	if (mPads.empty() || mShowing)
		return;

	const bool pressed = hotkeyPressed();
	if (mIgnoreUntilRelease)
	{
		// the chord is still held after the menu closed: wait for the player to let go
		if (!pressed)
			mIgnoreUntilRelease = false;
		return;
	}

	// two polls in a row: a glitch in one reading does not open the menu
	mPressedPolls = pressed ? mPressedPolls + 1 : 0;
	if (mPressedPolls < 2)
		return;

	mPressedPolls = 0;
	mIgnoreUntilRelease = true;

	try
	{
		show();
	}
	catch (const std::exception& e)
	{
		LOG(LogError) << "ControlCenter: " << e.what();
	}
}

void ControlCenter::buildSaveStates()
{
	mSaveEntries.clear();

	if (mGame == nullptr)
		return;

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getSystem() == nullptr)
		return;

	// melonDS has no command line option for a state file. Its slots are <rom>.ml1 ... .ml8,
	// loaded with F1 ... F8 while the game runs.
	if (source->getEmulator() == "melonds")
	{
		const std::string directory = Utils::FileSystem::combine(Paths::getSavesPath(), source->getSystem()->getName());
		const std::string stem = Utils::FileSystem::getStem(source->getPath());

		for (int slot = 1; slot <= 8; ++slot)
		{
			const std::string path = Utils::FileSystem::combine(directory, stem + ".ml" + std::to_string(slot));
			if (!Utils::FileSystem::exists(path))
				continue;

			SaveEntry entry;
			entry.display.slot = slot;
			entry.display.label = _("SLOT") + " " + std::to_string(slot);
			entry.display.date = Utils::FileSystem::getFileModificationDate(path).toLocalTimeString();
			entry.melonDS = true;
			mSaveEntries.push_back(entry);
		}

		return;
	}

	if (!SaveStateRepository::isEnabled(source))
		return;

	SaveStateRepository* repository = source->getSystem()->getSaveStateRepository();
	repository->refresh();

	for (SaveState* state : repository->getSaveStates(source))
	{
		if (state == nullptr || !state->isSlotValid() || state->slot < -1)
			continue;

		SaveEntry entry;
		entry.display.slot = state->slot;
		entry.display.label = state->slot == -1 ? _("AUTO SAVE") : _("SLOT") + " " + std::to_string(state->slot);
		entry.display.date = state->creationDate.toLocalTimeString();
		entry.state = state;
		mSaveEntries.push_back(entry);
	}

	std::sort(mSaveEntries.begin(), mSaveEntries.end(), [](const SaveEntry& a, const SaveEntry& b)
	    { return a.state->creationDate > b.state->creationDate; });
}

void ControlCenter::loadSaveState(int index)
{
	if (index < 0 || index >= static_cast<int>(mSaveEntries.size()))
		return;

	const SaveEntry& entry = mSaveEntries[index];
	if (entry.melonDS)
	{
		// the card hides first, then sendMelonDSState() sends F1-F8 to the focused game
		mPendingKeySlot = entry.display.slot;
	}
	else if (entry.state != nullptr)
	{
		mGame->requestRestartAtState(entry.state);
		mQuitRequested = true;
	}
}

void ControlCenter::sendMelonDSState(int slot)
{
	if (slot < 1 || slot > 8)
		return;

	// give the window manager a moment to focus the game again
	SDL_Delay(250);

	UinputKeyboard keyboard;
	if (!keyboard.open())
		return;

	keyboard.press(KEY_F1 + slot - 1);
	LOG(LogInfo) << "ControlCenter: loading melonDS state slot " << slot;
}

void ControlCenter::show()
{
	SDL_Window* sdlWindow = Renderer::getSDLWindow();
	if (sdlWindow == nullptr)
		return;

	mShowing = true;

	// The game launch unloaded ES's fonts and textures. Reload them before building the card,
	// without reinitialising the input manager the game still shares.
	mWindow->init(false, false);

	SDL_ShowWindow(sdlWindow);

	// A fullscreen game stays above a normal always-on-top window in KWin. Take the fullscreen
	// layer while the card is open, then give the game its screen back.
	mWasFullscreen = (SDL_GetWindowFlags(sdlWindow) & SDL_WINDOW_FULLSCREEN) != 0;
	if (!mWasFullscreen)
	{
		SDL_GetWindowPosition(sdlWindow, &mSavedX, &mSavedY);
		SDL_GetWindowSize(sdlWindow, &mSavedW, &mSavedH);
		SDL_SetWindowFullscreen(sdlWindow, true);
	}

	SDL_SetWindowAlwaysOnTop(sdlWindow, true);
	SDL_RaiseWindow(sdlWindow);
	SDL_SetWindowKeyboardGrab(sdlWindow, true);
	SDL_SetWindowMouseGrab(sdlWindow, true);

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
	if (mGame != nullptr)
	{
		FileData* source = mGame->getSourceFileData();
		if (source != nullptr)
			saveStatesAvailable = source->getEmulator() == "melonds" || SaveStateRepository::isEnabled(source);
	}

	if (saveStatesAvailable)
		buildSaveStates();

	std::vector<ControlCenterSaveState> saveStates;
	saveStates.reserve(mSaveEntries.size());
	for (const SaveEntry& entry : mSaveEntries)
		saveStates.push_back(entry.display);

	GuiControlCenter* gui = new GuiControlCenter(
	    mWindow, mGame != nullptr ? mGame->getName() : "", volume, volumeAvailable,
	    saveStates, saveStatesAvailable,
	    [backend, volumeControl, volumeAvailable](int value)
	    {
		    if (backend != AudioBackend::None)
			    setSystemVolume(backend, value);
		    else if (volumeAvailable)
			    volumeControl->setVolume(value);
	    },
	    [this]
	    { mQuitRequested = true; },
	    [this](int index)
	    { loadSaveState(index); });

	// The chord that opened the card may still be in the event queue; the select release would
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

		const int now = SDL_GetTicks();
		const int deltaTime = std::max(1, now - lastTime);
		lastTime = now;

		mWindow->update(deltaTime);
		mWindow->render();
		Renderer::swapBuffers();

		SDL_Delay(16);
	}

	mWindow->removeGui(gui);
	delete gui;

	hide();

	if (mPendingKeySlot > 0)
	{
		const int slot = mPendingKeySlot;
		mPendingKeySlot = 0;
		sendMelonDSState(slot);
	}
}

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
		}

		// the game is underneath: hiding the card gives it the screen back
		SDL_HideWindow(sdlWindow);

		// free the fonts and textures again while the game runs
		mWindow->deinit(false);
	}

	mShowing = false;
}
