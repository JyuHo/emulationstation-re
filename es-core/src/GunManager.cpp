#include "GunManager.h"
#include "Log.h"
#include "utils/Platform.h"
#include "Window.h"
#include <SDL3/SDL.h>
#include <iostream>
#include <assert.h>
#include <algorithm>
#include "utils/StringUtil.h"
#include "LocaleES.h"
#include "renderers/Renderer.h"
#include "InputManager.h"
#include <vector>

#ifdef HAVE_UDEV
#include <poll.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/input.h>
#include <unistd.h>
#define test_bit(array, bit) (array[bit / 8] & (1 << (bit % 8)))
#endif

GunManager::GunManager()
{
#ifdef HAVE_UDEV
	udev = udev_new();
	if (udev != NULL)
	{
		udev_monitor = udev_monitor_new_from_netlink(udev, "udev");
		if (udev_monitor)
		{
			udev_monitor_filter_add_match_subsystem_devtype(udev_monitor, "input", NULL);
			udev_monitor_enable_receiving(udev_monitor);
		}
	}
	udev_initial_gunsList();
#endif
}

GunManager::~GunManager()
{
#ifdef HAVE_UDEV
	if (udev != NULL)
	{
		// close guns
		for (auto gun : mGuns)
		{
			udev_closeGun(gun);
			delete gun;
		}

		mGuns.clear();

		if (udev_monitor)
			udev_monitor_unref(udev_monitor);

		udev_unref(udev);
	}
#endif
}
