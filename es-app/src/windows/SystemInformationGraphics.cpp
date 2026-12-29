// The display adapters that Windows shows to the system information page.
#include "windows/SystemInformationValues.h"

#include "utils/StringUtil.h"
#include "windows/RegistryValue.h"
#include "windows/WindowsText.h"

#include <windows.h>

#include <algorithm>
#include <string>
#include <vector>

std::string windowsGraphicsText()
{
	std::vector<std::string> names;
	for (DWORD index = 0;; ++index)
	{
		DISPLAY_DEVICEW device = {};
		device.cb = sizeof(device);
		if (!EnumDisplayDevicesW(nullptr, index, &device, 0))
			break;
		const std::string name = Utils::String::trim(Windows::toUtf8(device.DeviceString));
		if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end())
			names.push_back(name);
	}
	if (names.empty())
	{
		const std::string name = windowsRegistryText(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"DriverDesc");
		if (!name.empty())
			names.push_back(name);
	}

	std::string text;
	for (const std::string& name : names)
	{
		if (!text.empty())
			text += ", ";
		text += name;
	}
	return text;
}
