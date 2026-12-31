#include "GunManager.h"

#include "Log.h"
#include "Window.h"
#include "utils/StringUtil.h"
#include "LocaleES.h"
#include "renderers/Renderer.h"
#include "InputManager.h"
#include "es_rust_core_input.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <vector>

#ifdef HAVE_UDEV
#include <poll.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/input.h>
#include <unistd.h>
#define test_bit(array, bit) (array[bit / 8] & (1 << (bit % 8)))
#endif

// Reads evdev events from a gun and updates its cursor state, plus the per-frame
// update loop that applies button, axis and motion events. Relative motion is
// accumulated into the absolute cursor position and clamped to the screen; the
// same code path serves USB, Bluetooth and virtual (Wii-style) guns.
int GunManager::readGunEvents(Gun* gun)
{
#ifdef HAVE_UDEV
	int len;
	struct input_event input_events[64];

	while ((len = read(gun->fd, input_events, sizeof(input_events))) > 0)
	{
		for (unsigned i = 0; i < len / sizeof(input_event); i++)
		{
			if (input_events[i].type == EV_KEY)
			{
				// printf("key, code=%i, value=%i\n", input_events[i].code, input_events[i].value);
				gun->m_lastTick = SDL_GetTicks();

				const EsCoreGunKey action = es_core_gun_key_action(input_events[i].code, input_events[i].value);
				switch (action.action)
				{
				case ES_GUN_CALIBRATION_START:
					// starting calibration
					gun->mIsCalibrating = true;
					return 1;
				case ES_GUN_CALIBRATION_STOP:
					// stopping calibration
					gun->mIsCalibrating = false;
					return 2;
				case ES_GUN_LEFT:
					gun->mLButtonDown = action.pressed;
					break;
				case ES_GUN_RIGHT:
					gun->mRButtonDown = action.pressed;
					break;
				case ES_GUN_MIDDLE:
					gun->mStartButtonDown = action.pressed;
					break;
				case ES_GUN_SELECT:
					gun->mSelectButtonDown = action.pressed;
					break;
				case ES_GUN_UP:
					gun->mDPadUpButtonDown = action.pressed;
					break;
				case ES_GUN_DOWN:
					gun->mDPadDownButtonDown = action.pressed;
					break;
				case ES_GUN_LEFT_PAD:
					gun->mDPadLeftButtonDown = action.pressed;
					break;
				case ES_GUN_RIGHT_PAD:
					gun->mDPadRightButtonDown = action.pressed;
					break;
				case ES_GUN_NONE:
					break;
				}
			}
		}
	}
#endif

	return 0;
}

Gun::~Gun()
{
}

bool Gun::isLastTickElapsed()
{
#ifdef HAVE_UDEV
	return es_core_gun_tick_elapsed(SDL_GetTicks(), m_lastTick, mIsCalibrating);
#else
	return es_core_gun_tick_elapsed(SDL_GetTicks(), m_lastTick, false);
#endif
}

void GunManager::updateGuns(Window* window)
{
#ifdef HAVE_UDEV
	const char* val_gun;
	const char* val_gunborder;
	bool bGunborder;
	const char* action;

	while (udev_monitor && udev_input_poll_hotplug_available(udev_monitor))
	{
		struct udev_device* dev = udev_monitor_receive_device(udev_monitor);
		bool dev_handled = false;

		if (dev != NULL)   // NOLINT
		{
			val_gun = udev_device_get_property_value(dev, "ID_INPUT_GUN");   // ID_INPUT_GUN and ID_INPUT_MOUSE for some tests
			val_gunborder = udev_device_get_property_value(dev, "ID_INPUT_GUN_NEED_BORDERS");
			bGunborder = false;

			if (val_gunborder != NULL && strncmp(val_gunborder, "1", 1) == 0)   // NOLINT
				bGunborder = true;

			action = udev_device_get_action(dev);

			if (action != NULL && val_gun != NULL && strncmp(val_gun, "1", 1) == 0)   // NOLINT
			{
				if (strncmp(action, "add", 3) == 0)
				{
					if (udev_addGun(dev, window, bGunborder))
						dev_handled = true;
				}
				else if (strncmp(action, "remove", 6) == 0)
				{
					if (udev_removeGun(dev, window))
						dev_handled = true;
				}
			}

			if (!dev_handled)
				udev_device_unref(dev);   // not handled, clean it
		}
	}
#endif

	float gunMoveTolerence = Settings::getInstance()->getFloat("GunMoveTolerence") / 100.0;

	int gunEvent = 0;
	for (Gun* gun : mGuns)
	{
		GunData* data = gun;
		GunData oldGun = *data;

		int evt = readGunEvents(gun);
		if (evt != 0)
			gunEvent = evt;

		updateGunPosition(gun);

		if (es_core_gun_position_changed(oldGun.mX, oldGun.mY, gun->mX, gun->mY, gunMoveTolerence))
			window->processMouseMove(gun->x(), gun->y(), true);

#ifdef HAVE_UDEV
		// gun pads
		const EsCoreGunButtons before{ static_cast<bool>(oldGun.isDPadUpButtonDown()), static_cast<bool>(oldGun.isDPadDownButtonDown()), static_cast<bool>(oldGun.isDPadLeftButtonDown()),
			static_cast<bool>(oldGun.isDPadRightButtonDown()), static_cast<bool>(oldGun.isStartButtonDown()), static_cast<bool>(oldGun.isSelectButtonDown()) };
		const EsCoreGunButtons after{ static_cast<bool>(gun->isDPadUpButtonDown()), static_cast<bool>(gun->isDPadDownButtonDown()), static_cast<bool>(gun->isDPadLeftButtonDown()),
			static_cast<bool>(gun->isDPadRightButtonDown()), static_cast<bool>(gun->isStartButtonDown()), static_cast<bool>(gun->isSelectButtonDown()) };
		EsCoreGunButtonEvent events[6];
		const size_t count = es_core_gun_button_events(&before, &after, events, 6);
		for (size_t i = 0; i < count; i++)
			window->input(InputManager::getInstance()->getInputConfigByDevice(DEVICE_GUN), Input(DEVICE_GUN, TYPE_BUTTON, events[i].code, events[i].pressed ? 1 : 0, true));
#endif
	}

	if (gunEvent == 1 || gunEvent == 2)
		window->setGunCalibrationState(gunEvent == 1);
}

void GunManager::renumberGuns()
{
	// Renumber guns
	int idx = 0;
	for (Gun* gun : mGuns)
		gun->mIndex = idx++;
}

bool GunManager::isReplacingMouse()
{
	return false;
}

bool GunManager::updateGunPosition(Gun* gun)
{
#ifdef HAVE_UDEV
	struct input_absinfo absinfo;

	float x = gun->mX;   // NOLINT
	float y = gun->mY;   // NOLINT

	if (ioctl(gun->fd, EVIOCGABS(ABS_X), &absinfo) == -1)
		return false;

	x = es_core_gun_normalized_position(absinfo.value, absinfo.minimum, absinfo.maximum);

	if (ioctl(gun->fd, EVIOCGABS(ABS_Y), &absinfo) == -1)
		return false;

	y = es_core_gun_normalized_position(absinfo.value, absinfo.minimum, absinfo.maximum);

	if (x != gun->mX || y != gun->mY)
	{
		gun->mX = x;
		gun->mY = y;
		gun->m_lastTick = SDL_GetTicks();
	}

	return true;
#endif

	return false;
}
