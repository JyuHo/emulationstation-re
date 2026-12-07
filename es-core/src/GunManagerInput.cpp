#include "GunManager.h"

#include "Log.h"
#include "Window.h"
#include "utils/StringUtil.h"
#include "LocaleES.h"
#include "renderers/Renderer.h"
#include "InputManager.h"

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

				switch (input_events[i].code)
				{
				case KEY_CONFIG:
					if (input_events[i].value == 1)
					{
						// starting calibration
						gun->mIsCalibrating = true;
						return 1;
					}
					else
					{
						// stopping calibration
						gun->mIsCalibrating = false;
						return 2;
					}
					break;
				case BTN_LEFT:
					gun->mLButtonDown = (input_events[i].value != 0);
					break;
				case BTN_RIGHT:
					gun->mRButtonDown = (input_events[i].value != 0);
					break;
				case BTN_MIDDLE:
					gun->mStartButtonDown = (input_events[i].value != 0);
					break;
				case BTN_1:
					gun->mSelectButtonDown = (input_events[i].value != 0);
					break;
				case BTN_5:
					gun->mDPadUpButtonDown = (input_events[i].value != 0);
					break;
				case BTN_6:
					gun->mDPadDownButtonDown = (input_events[i].value != 0);
					break;
				case BTN_7:
					gun->mDPadLeftButtonDown = (input_events[i].value != 0);
					break;
				case BTN_8:
					gun->mDPadRightButtonDown = (input_events[i].value != 0);
					break;
				}
			}
		}
	}
#endif

	return 0;
}

class Stabilizer
{
  public:
	Stabilizer()
	{
		mWindowSize = 6;
		mBuffer.resize(mWindowSize);
	}

	void add(float x, float y)
	{
		mBuffer.push_back({ x, y });
		if ((int)mBuffer.size() > mWindowSize)
			mBuffer.pop_front();
	}

	std::pair<float, float> getStabilizedPosition()
	{
		if (mBuffer.empty())
			return { 0.0f, 0.0f };

		float sumX = 0.0f, sumY = 0.0f;
		for (const auto& pos : mBuffer)
		{
			sumX += pos.first;
			sumY += pos.second;
		}

		return { sumX / (float)mBuffer.size(), sumY / (float)mBuffer.size() };
	}

  private:
	int mWindowSize;
	std::deque<std::pair<float, float>> mBuffer;
};

Gun::~Gun()
{
	if (m_pStabilizer != nullptr)
	{
		delete m_pStabilizer;
		m_pStabilizer = nullptr;
	}
}

Stabilizer* Gun::getStabilizer()
{
	if (m_pStabilizer == nullptr)
		m_pStabilizer = new Stabilizer();

	return m_pStabilizer;
}

bool Gun::isLastTickElapsed()
{
#ifdef HAVE_UDEV
	if (mIsCalibrating)
		return false;
#endif

	return m_lastTick == 0 || (SDL_GetTicks() - m_lastTick) > 5000;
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

		if (fabsf(oldGun.mX - gun->mX) > gunMoveTolerence || fabsf(oldGun.mY - gun->mY) > gunMoveTolerence)
			window->processMouseMove(gun->x(), gun->y(), true);

#ifdef HAVE_UDEV
		// gun pads
		if (gun->isDPadUpButtonDown() != oldGun.isDPadUpButtonDown())
			window->input(InputManager::getInstance()->getInputConfigByDevice(DEVICE_GUN), Input(DEVICE_GUN, TYPE_BUTTON, BTN_5, gun->isDPadUpButtonDown() ? 1 : 0, true));

		if (gun->isDPadDownButtonDown() != oldGun.isDPadDownButtonDown())
			window->input(InputManager::getInstance()->getInputConfigByDevice(DEVICE_GUN), Input(DEVICE_GUN, TYPE_BUTTON, BTN_6, gun->isDPadDownButtonDown() ? 1 : 0, true));

		if (gun->isDPadLeftButtonDown() != oldGun.isDPadLeftButtonDown())
			window->input(InputManager::getInstance()->getInputConfigByDevice(DEVICE_GUN), Input(DEVICE_GUN, TYPE_BUTTON, BTN_7, gun->isDPadLeftButtonDown() ? 1 : 0, true));

		if (gun->isDPadRightButtonDown() != oldGun.isDPadRightButtonDown())
			window->input(InputManager::getInstance()->getInputConfigByDevice(DEVICE_GUN), Input(DEVICE_GUN, TYPE_BUTTON, BTN_8, gun->isDPadRightButtonDown() ? 1 : 0, true));

		// start / select
		if (gun->isStartButtonDown() != oldGun.isStartButtonDown())
			window->input(InputManager::getInstance()->getInputConfigByDevice(DEVICE_GUN), Input(DEVICE_GUN, TYPE_BUTTON, BTN_MIDDLE, gun->isStartButtonDown() ? 1 : 0, true));

		if (gun->isSelectButtonDown() != oldGun.isSelectButtonDown())
			window->input(InputManager::getInstance()->getInputConfigByDevice(DEVICE_GUN), Input(DEVICE_GUN, TYPE_BUTTON, BTN_1, gun->isSelectButtonDown() ? 1 : 0, true));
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

	x = ((float)(absinfo.value - absinfo.minimum)) / ((float)(absinfo.maximum - absinfo.minimum));

	if (ioctl(gun->fd, EVIOCGABS(ABS_Y), &absinfo) == -1)
		return false;

	y = ((float)(absinfo.value - absinfo.minimum)) / ((float)(absinfo.maximum - absinfo.minimum));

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
