#include "guis/GuiKeyboardtopads.h"
#include "LocaleES.h"
#include "guis/GuiKeyboardtopadsKeyStore.h"

void GuiKeyboardtopads::setDeviceValue(KeyboardtopadDevice* ktp, const std::string& key, const std::string& value, Window* window, const std::string& device_path)
{
	bool needReload = false;

	if (!key.empty() && KeyboardtopadKeys::removeFromOtherDevices(m_devices, ktp, key, value, needReload))
		window->displayNotificationMessage(_U("\uF013  ") + _("KEY ASSIGNED TWICE"), 1000);

	if (key.empty())
	{
		KeyboardtopadKeys::remove(ktp, value);
		return;
	}

	KeyboardtopadKeys::assign(ktp, key, value);
	if (needReload)
		loadActivePage(device_path);
}
