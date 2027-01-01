// The display adapters that Windows shows to the system information page.
#include "windows/SystemInformationValues.h"

#include "es_rust_windows_information.h"
#include "utils/RustText.h"
#include "windows/RegistryValue.h"
#include "windows/WindowsText.h"

#include <windows.h>

#include <string>
#include <vector>

using Utils::RustText::append;
using Utils::RustText::view;

std::string windowsGraphicsText()
{
	std::vector<std::string> devices;
	for (DWORD index = 0;; ++index)
	{
		DISPLAY_DEVICEW device = {};
		device.cb = sizeof(device);
		if (!EnumDisplayDevicesW(nullptr, index, &device, 0))
			break;
		devices.push_back(Windows::toUtf8(device.DeviceString));
	}

	std::vector<EsText> texts;
	texts.reserve(devices.size());
	for (const std::string& device : devices)
		texts.push_back(view(device));

	const std::string fallback = windowsRegistryText(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"DriverDesc");
	std::string text;
	es_windows_graphics_text({ texts.data(), texts.size() }, view(fallback), &text, append);
	return text;
}
