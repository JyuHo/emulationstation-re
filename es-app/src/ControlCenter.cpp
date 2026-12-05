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
#include "Window.h"
#include "guis/GuiControlCenter.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/TimeUtil.h"

#include <SDL3/SDL.h>

#include <dlfcn.h>
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <linux/uinput.h>
#include <spawn.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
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
#include <vector>

extern char** environ;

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

	// SDL_HideWindow can leave an Xwayland window mapped for a moment under KWin; unmap it at
	// the X11 level too so the game is not covered by a stale overlay frame.
	void setX11Mapped(SDL_Window* window, bool mapped)
	{
		SDL_PropertiesID props = SDL_GetWindowProperties(window);
		const Sint64 windowNumber = SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
		if (windowNumber == 0)
			return;

		void* library = dlopen("libX11.so.6", RTLD_LAZY);
		if (library == nullptr)
			return;

		using XOpenDisplayFn = void* (*)(const char*);
		using XWindowFn = int (*)(void*, unsigned long);
		using XFlushFn = int (*)(void*);
		using XCloseDisplayFn = int (*)(void*);

		auto openDisplay = reinterpret_cast<XOpenDisplayFn>(dlsym(library, "XOpenDisplay"));
		auto unmapWindow = reinterpret_cast<XWindowFn>(dlsym(library, "XUnmapWindow"));
		auto mapWindow = reinterpret_cast<XWindowFn>(dlsym(library, "XMapWindow"));
		auto flush = reinterpret_cast<XFlushFn>(dlsym(library, "XFlush"));
		auto closeDisplay = reinterpret_cast<XCloseDisplayFn>(dlsym(library, "XCloseDisplay"));

		if (openDisplay != nullptr && unmapWindow != nullptr && mapWindow != nullptr && flush != nullptr && closeDisplay != nullptr)
		{
			void* display = openDisplay(nullptr);
			if (display != nullptr)
			{
				(mapped ? mapWindow : unmapWindow)(display, static_cast<unsigned long>(windowNumber));
				flush(display);
				closeDisplay(display);
			}
		}

		dlclose(library);
	}

	bool commandExists(const char* command)
	{
		const char* path = std::getenv("PATH");
		if (path == nullptr)
			return false;

		const std::string dirs(path);
		size_t start = 0;
		while (start <= dirs.size())
		{
			const size_t end = dirs.find(':', start);
			std::string dir = dirs.substr(start, end == std::string::npos ? std::string::npos : end - start);
			if (dir.empty())
				dir = ".";

			if (access((dir + "/" + command).c_str(), X_OK) == 0)
				return true;

			if (end == std::string::npos)
				break;

			start = end + 1;
		}

		return false;
	}

	bool waitForFile(const std::string& path, int milliseconds)
	{
		for (int waited = 0; waited < milliseconds; waited += 100)
		{
			if (Utils::FileSystem::exists(path))
				return true;
			SDL_Delay(100);
		}

		return Utils::FileSystem::exists(path);
	}

	// Runs a program without a shell: paths and environment values are single argv
	// entries, never reinterpreted by /bin/sh.
	bool runProcess(const std::vector<std::string>& args)
	{
		if (args.empty())
			return false;

		std::vector<char*> argv;
		argv.reserve(args.size() + 1);
		for (const std::string& arg : args)
			argv.push_back(const_cast<char*>(arg.c_str()));
		argv.push_back(nullptr);

		pid_t pid = 0;
		if (posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ) != 0)
			return false;

		int status = 0;
		while (waitpid(pid, &status, 0) < 0)
		{
			if (errno != EINTR)
				return false;
		}

		return WIFEXITED(status) && WEXITSTATUS(status) == 0;
	}

	// Captures the screen while the game is in front, for the state thumbnail. The first tool
	// that exists is used; the game is already focused and the panel is hidden.
	bool captureScreen(const std::string& path)
	{
		unlink(path.c_str());

		const char* wayland = std::getenv("WAYLAND_DISPLAY");
		if (wayland != nullptr && *wayland != '\0' && commandExists("grim"))
		{
			if (runProcess({ "grim", path }) && waitForFile(path, 1000))
				return true;
		}

		if (commandExists("spectacle"))
		{
			if (runProcess({ "spectacle", "-b", "-n", "-f", "-o", path }) && waitForFile(path, 2000))
				return true;
		}

		const char* display = std::getenv("DISPLAY");
		if (display != nullptr && *display != '\0' && commandExists("ffmpeg"))
		{
			int width = 1920;
			int height = 1080;
			if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay()))
			{
				width = mode->w;
				height = mode->h;
			}

			const std::string size = std::to_string(width) + "x" + std::to_string(height);
			if (runProcess({ "ffmpeg", "-loglevel", "error", "-f", "x11grab", "-video_size", size,
			        "-i", display, "-frames:v", "1", "-y", path }) &&
			    waitForFile(path, 2000))
				return true;
		}

		if (commandExists("import"))
		{
			if (runProcess({ "import", "-window", "root", path }) && waitForFile(path, 2000))
				return true;
		}

		if (commandExists("scrot"))
		{
			if (runProcess({ "scrot", path }) && waitForFile(path, 1000))
				return true;
		}

		return false;
	}

	// A short-lived uinput keyboard for melonDS, whose save states can only be loaded with F1-F8
	// (it has no command-line option for a state file). The panel is hidden before it is used, so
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

			ioctl(mFd, UI_SET_KEYBIT, KEY_LEFTSHIFT);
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
			send(code, 1);
			usleep(30000);
			send(code, 0);
		}

		void pressWithShift(int code)
		{
			// melonDS's Qt shortcut only sees the modifier if it is already down
			send(KEY_LEFTSHIFT, 1);
			usleep(100000);
			send(code, 1);
			usleep(30000);
			send(code, 0);
			send(KEY_LEFTSHIFT, 0);
		}

	  private:
		void send(int code, int value)
		{
			if (mFd < 0)
				return;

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
		}

		int mFd = -1;
	};
}   // namespace

ControlCenter::ControlCenter(Window* window, FileData* game, const std::vector<Controller>& controllers,
    const std::function<void(bool)>& pauseGame, const std::function<void(bool)>& setBezelVisible)
    : mWindow(window), mGame(game), mPauseGame(pauseGame), mSetBezelVisible(setBezelVisible)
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
		const InputBinding* saveState = pad.find("y");
		if (hotkey == nullptr || action == nullptr || sameInput(*hotkey, *action))
			continue;
		if (hotkey->type == InputBinding::Type::Key || action->type == InputBinding::Type::Key)
			continue;

		SDL_JoystickID id = ids != nullptr ? findJoystick(pad, ids, count) : 0;
		SDL_Joystick* joystick = id != 0 ? SDL_OpenJoystick(id) : nullptr;
		if (joystick == nullptr)
			continue;

		InputBinding save = saveState != nullptr && saveState->type != InputBinding::Type::Key ? *saveState : InputBinding{};
		mPads.push_back({ joystick, *hotkey, *action, save });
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

bool ControlCenter::saveStatePressed()
{
	if (mPads.empty())
		return false;

	SDL_UpdateJoysticks();

	bool pressed = false;
	for (const Pad& pad : mPads)
		pressed = pressed || (pad.saveState.id >= 0 && isPressed(pad.joystick, pad.hotkey) && isPressed(pad.joystick, pad.saveState));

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
		if (mPauseGame)
			mPauseGame(false);
		if (mSetBezelVisible)
			mSetBezelVisible(true);
		LOG(LogError) << "ControlCenter: " << e.what();
	}
}

std::string ControlCenter::melonDSStatePath(int slot) const
{
	if (mGame == nullptr || slot < 1 || slot > 8)
		return "";

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getSystem() == nullptr)
		return "";

	const std::string directory = Utils::FileSystem::combine(Paths::getSavesPath(), source->getSystem()->getName());
	const std::string stem = Utils::FileSystem::getStem(source->getPath());
	return Utils::FileSystem::combine(directory, stem + ".ml" + std::to_string(slot));
}

void ControlCenter::buildSaveStates()
{
	mSaveEntries.clear();

	// states created while the game runs must be visible even if a previous listing cached the
	// directory without them
	Utils::FileSystem::FileSystemCache::reset();

	if (mGame == nullptr)
		return;

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getSystem() == nullptr)
		return;

	// melonDS has no command line option for a state file. Its slots are <rom>.ml1 ... .ml8,
	// loaded with F1 ... F8 while the game runs.
	if (source->getEmulator() == "melonds")
	{
		for (int slot = 1; slot <= 8; ++slot)
		{
			const std::string path = melonDSStatePath(slot);
			if (!Utils::FileSystem::exists(path))
				continue;

			SaveEntry entry;
			entry.display.slot = slot;
			entry.display.label = _("SLOT") + " " + std::to_string(slot);
			entry.display.date = Utils::FileSystem::getFileModificationDate(path).toLocalTimeString();
			if (Utils::FileSystem::exists(path + ".png"))
				entry.display.thumbnail = path + ".png";
			entry.fileName = path;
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
		entry.display.thumbnail = state->getScreenShot();
		entry.fileName = state->fileName;
		entry.state = state;
		mSaveEntries.push_back(entry);
	}

	std::sort(mSaveEntries.begin(), mSaveEntries.end(), [](const SaveEntry& a, const SaveEntry& b)
	    { return a.state->creationDate > b.state->creationDate; });
}

std::vector<ControlCenterSaveState> ControlCenter::displaySaveStates() const
{
	std::vector<ControlCenterSaveState> result;
	result.reserve(mSaveEntries.size());
	for (const SaveEntry& entry : mSaveEntries)
		result.push_back(entry.display);

	return result;
}

void ControlCenter::deleteSaveState(int index)
{
	LOG(LogInfo) << "ControlCenter: deleting save state " << index;
	if (index < 0 || index >= static_cast<int>(mSaveEntries.size()) || mGame == nullptr)
		return;

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getSystem() == nullptr)
		return;

	const SaveEntry entry = mSaveEntries[index];
	if (entry.melonDS)
	{
		const bool removed = Utils::FileSystem::removeFile(entry.fileName);
		LOG(LogInfo) << "ControlCenter: removed " << entry.fileName << " (" << removed << ")";
		// remove the sidecar thumbnails older versions created next to the state
		Utils::FileSystem::removeFile(entry.fileName + ".png");
	}
	else if (entry.state != nullptr)
	{
		const std::shared_ptr<SaveStateConfig> config = entry.state->config;
		entry.state->remove();

		SaveStateRepository* repository = source->getSystem()->getSaveStateRepository();
		if (config != nullptr)
			SaveStateRepository::renumberSlots(source, config);
		repository->refresh();
	}

	buildSaveStates();
}

void ControlCenter::createSaveState()
{
	if (mGame == nullptr)
		return;

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getEmulator() != "melonds")
		return;   // the other emulators have no portable save-state shortcut

	bool used[9] = {};
	for (const SaveEntry& entry : mSaveEntries)
		if (entry.melonDS && entry.display.slot >= 1 && entry.display.slot <= 8)
			used[entry.display.slot] = true;

	for (int slot = 1; slot <= 8; ++slot)
	{
		if (used[slot])
			continue;

		mPendingSaveSlot = slot;
		LOG(LogInfo) << "ControlCenter: saving melonDS state slot " << slot;
		return;
	}

	LOG(LogWarning) << "ControlCenter: all melonDS save-state slots are used";
}

void ControlCenter::sendMelonDSSave(int slot)
{
	if (slot < 1 || slot > 8)
		return;

	// Give the window manager time to hide the panel and focus the game again. The screenshot
	// must be taken before Shift+F1 so it shows the game at the state being saved.
	SDL_Delay(1000);

	const std::string state = melonDSStatePath(slot);
	if (!state.empty() && !captureScreen(state + ".png"))
		LOG(LogWarning) << "ControlCenter: cannot capture a thumbnail for melonDS state slot " << slot;

	UinputKeyboard keyboard;
	if (!keyboard.open())
	{
		if (!state.empty())
			Utils::FileSystem::removeFile(state + ".png");
		return;
	}

	keyboard.pressWithShift(KEY_F1 + slot - 1);
}

void ControlCenter::loadSaveState(int index)
{
	if (index < 0 || index >= static_cast<int>(mSaveEntries.size()))
		return;

	const SaveEntry& entry = mSaveEntries[index];
	if (entry.melonDS)
	{
		// the panel hides first, then sendMelonDSState() sends F1-F8 to the focused game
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

	// A standalone game can have an external bezel above the full-screen ES window. Hide it
	// before raising the panel, else the bezel art covers the sidebar.
	if (mSetBezelVisible)
		mSetBezelVisible(false);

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
	if (!mWasFullscreen)
	{
		SDL_GetWindowPosition(sdlWindow, &mSavedX, &mSavedY);
		SDL_GetWindowSize(sdlWindow, &mSavedW, &mSavedH);
		SDL_SetWindowFullscreen(sdlWindow, true);
	}

	// The compositor applies fullscreen asynchronously. Wait for it, then resize the renderer
	// so the sidebar spans the whole screen and the GL viewport matches the window.
	SDL_SyncWindow(sdlWindow);
	int overlayW = 0;
	int overlayH = 0;
	if (SDL_GetWindowSize(sdlWindow, &overlayW, &overlayH) && overlayW > 0 && overlayH > 0 &&
	    Renderer::onScreenSizeChanged(overlayW, overlayH))
		LOG(LogInfo) << "ControlCenter: overlay renderer is " << overlayW << "x" << overlayH;

	// A fullscreen change on a hidden window can leave it minimized in the compositor.
	SDL_RestoreWindow(sdlWindow);
	SDL_SetWindowAlwaysOnTop(sdlWindow, true);
	SDL_RaiseWindow(sdlWindow);
	SDL_SetWindowKeyboardGrab(sdlWindow, true);
	SDL_SetWindowMouseGrab(sdlWindow, true);

	// Wait for the compositor to activate the overlay before freezing the game. A stopped game
	// can leave the focus chain without an active window, and KWin then restacks the game above
	// the sidebar. Once ES has the focus, pausing the game keeps it from receiving menu inputs.
	for (int i = 0; i < 25 && (SDL_GetWindowFlags(sdlWindow) & SDL_WINDOW_INPUT_FOCUS) == 0; ++i)
	{
		SDL_PumpEvents();
		SDL_Delay(20);
	}

	if (mPauseGame)
		mPauseGame(true);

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

	bool gamePaused = true;
	auto setGamePaused = [this, &gamePaused](bool paused)
	{
		if (gamePaused == paused)
			return;
		gamePaused = paused;
		if (mPauseGame)
			mPauseGame(paused);
	};

	GuiControlCenter* gui = nullptr;
	gui = new GuiControlCenter(
	    mWindow, mGame != nullptr ? mGame->getName() : "", volume, volumeAvailable,
	    displaySaveStates(), saveStatesAvailable, saveStatesCreatable, saveStatesViaHotkey,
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
	    { loadSaveState(index); },
	    [this, &gui, saveStatesAvailable](int index)
	    {
		    deleteSaveState(index);
		    if (gui != nullptr)
			    gui->setSaveStates(displaySaveStates(), saveStatesAvailable);
	    },
	    [this]
	    { createSaveState(); },
	    [&setGamePaused](bool waiting)
	    {
		    // The emulator must run to receive its own Hotkey + Y chord.
		    setGamePaused(!waiting);
	    });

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
			setGamePaused(true);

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

	if (mPendingSaveSlot > 0)
	{
		const int slot = mPendingSaveSlot;
		mPendingSaveSlot = 0;
		sendMelonDSSave(slot);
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
