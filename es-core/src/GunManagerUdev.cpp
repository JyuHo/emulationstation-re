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

// Hotplug and sysfs discovery for light guns: initial enumeration, monitor
// polling, adding a device when it appears and closing it when it goes away.
#ifdef HAVE_UDEV
bool GunManager::udev_input_poll_hotplug_available(struct udev_monitor* dev)
{
	struct pollfd fds;

	fds.fd = udev_monitor_get_fd(dev);
	fds.events = POLLIN;
	fds.revents = 0;

	return (poll(&fds, 1, 0) == 1) && (fds.revents & POLLIN);   // NOLINT
}

void GunManager::udev_initial_gunsList()
{
	struct udev_list_entry* devs = NULL;   // NOLINT
	struct udev_list_entry* item = NULL;   // NOLINT
	const char* val_gunborder;
	bool bGunborder;

	struct udev_enumerate* enumerate = udev_enumerate_new(udev);
	udev_enumerate_add_match_property(enumerate, "ID_INPUT_GUN", "1");
	udev_enumerate_add_match_subsystem(enumerate, "input");
	udev_enumerate_scan_devices(enumerate);
	devs = udev_enumerate_get_list_entry(enumerate);

	for (item = devs; item; item = udev_list_entry_get_next(item))
	{
		const char* name = udev_list_entry_get_name(item);
		struct udev_device* dev = udev_device_new_from_syspath(udev, name);

		val_gunborder = udev_device_get_property_value(dev, "ID_INPUT_GUN_NEED_BORDERS");   // ID_INPUT_GUN and ID_INPUT_MOUSE for some tests
		bGunborder = false;

		if (val_gunborder != NULL && strncmp(val_gunborder, "1", 1) == 0)   // NOLINT
			bGunborder = true;

		if (udev_addGun(dev, NULL, bGunborder) == false)   // NOLINT
			udev_device_unref(dev);                        // unhandled device
	}
}

bool GunManager::udev_addGun(struct udev_device* dev, Window* window, bool needGunBorder)
{
	char ident[256];
	const char* devnode;
	unsigned char abscaps[(ABS_MAX / 8) + 1] = { '\0' };

	// check that devnode is of form /dev/input/eventXX (to not include devices aliases)
	devnode = udev_device_get_devnode(dev);
	if (devnode == NULL)   // NOLINT
		return false;
	if (strncmp(devnode, "/dev/input/event", 16) != 0)
		return false;

	int fd = open(devnode, O_RDONLY | O_NONBLOCK);
	if (fd < 0)
		return false;

	// check absolute capabilities
	if (ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(abscaps)), abscaps) == -1)
	{
		close(fd);
		return false;
	}

	// check absolute capabilities x and y
	if (((test_bit(abscaps, ABS_X)) && (test_bit(abscaps, ABS_Y))) == false)   // NOLINT
	{
		close(fd);
		return false;
	}

	LOG(LogInfo) << "Gun found at " << devnode;

	if (ioctl(fd, EVIOCGNAME(sizeof(ident)), ident) < 0)
		ident[0] = '\0';

	Gun* newgun = new Gun();
	newgun->mIndex = mGuns.size();
	newgun->mName = std::string(ident);
	newgun->devpath = devnode;
	newgun->dev = dev;
	newgun->fd = fd;
	newgun->mNeedBorders = needGunBorder;
	newgun->m_lastTick = SDL_GetTicks();

	if (!newgun->mName.empty() && window != NULL && Settings::getInstance()->getBool("ShowGunsNotifications"))   // NOLINT
		window->displayNotificationMessage(_U("\uF05B ") + Utils::String::format(_("%s connected").c_str(), Utils::String::trim(newgun->mName).c_str()));

	mGuns.push_back(newgun);

	return true;
}

void GunManager::udev_closeGun(Gun* gun)
{
	close(gun->fd);
	udev_device_unref(gun->dev);
}

bool GunManager::udev_removeGun(struct udev_device* dev, Window* window)
{
	const char* devnode;

	devnode = udev_device_get_devnode(dev);
	LOG(LogInfo) << "Gun removed at " << devnode;

	if (devnode == NULL)   // NOLINT
		return false;

	for (auto iter = mGuns.begin(); iter != mGuns.end(); iter++)
	{
		if ((*iter)->devpath == devnode)
		{
			LOG(LogInfo) << "Gun removed found at " << devnode;
			if (window != NULL && Settings::getInstance()->getBool("ShowGunsNotifications"))   // NOLINT
				window->displayNotificationMessage(_U("\uF05B ") + Utils::String::format(_("%s disconnected").c_str(), Utils::String::trim((*iter)->mName).c_str()));

			udev_closeGun(*iter);
			delete *iter;
			mGuns.erase(iter);

			renumberGuns();
			return true;
		}
	}
	return false;
}
float GunData::x()
{
	return mX * Renderer::getScreenWidth();
}
float GunData::y()
{
	return mY * Renderer::getScreenHeight();
}
#else
float GunData::x()
{
	return mX;
}
float GunData::y()
{
	return mY;
}
#endif

Gun::~Gun()
{
	if (m_pStabilizer != nullptr)
	{
		delete m_pStabilizer;
		m_pStabilizer = nullptr;
	}
}
