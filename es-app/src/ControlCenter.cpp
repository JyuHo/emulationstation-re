// Control center: the pad chord that opens the overlay panel, its debounce, and the save-state
// chord. The panel itself opens in show(), whose setup and event loop have their own files, as do
// the save-state list and the melonDS shortcuts.
#include "ControlCenter.h"
#include "ControlCenterInternal.h"
#include "GamePads.h"
#include "es_rust_control_center.h"

#include "Log.h"
#include "Settings.h"

#include <SDL3/SDL.h>

#include <exception>
#include <string>
#include <vector>

using es::launcher::Controller;
using es::launcher::InputBinding;
using namespace ControlCenterDetail;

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
		if (hotkey == nullptr || action == nullptr || GamePads::isSame(*hotkey, *action))
			continue;
		if (hotkey->type == InputBinding::Type::Key || action->type == InputBinding::Type::Key)
			continue;

		SDL_JoystickID id = GamePads::find(pad, ids, count);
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
		pressed = pressed || (GamePads::isPressed(pad.joystick, pad.hotkey) && GamePads::isPressed(pad.joystick, pad.action));

	return pressed;
}

bool ControlCenter::saveStatePressed()
{
	if (mPads.empty())
		return false;

	SDL_UpdateJoysticks();

	bool pressed = false;
	for (const Pad& pad : mPads)
		pressed = pressed || (pad.saveState.id >= 0 && GamePads::isPressed(pad.joystick, pad.hotkey) && GamePads::isPressed(pad.joystick, pad.saveState));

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
	const EsControlCenterPoll state = { mPressedPolls, mIgnoreUntilRelease };
	const EsControlCenterPollResult result = es_control_center_poll(pressed, &state);
	mPressedPolls = result.state.pressed_polls;
	mIgnoreUntilRelease = result.state.ignore_until_release;
	if (!result.opens)
		return;

	try
	{
		show();
	}
	catch (const std::exception& e)
	{
		LOG(LogError) << "ControlCenter: " << e.what();
		if (mShowing)
		{
			try
			{
				hide();
			}
			catch (const std::exception& hideError)
			{
				LOG(LogError) << "ControlCenter: hide after error failed: " << hideError.what();
			}
			mShowing = false;
		}
		if (mPauseGame)
			mPauseGame(false);
		if (mSetBezelVisible)
			mSetBezelVisible(true);
	}
}
