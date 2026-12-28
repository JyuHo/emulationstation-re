// The operating system, processor and memory, as Windows tells them to the information page.
#include "windows/SystemInformationValues.h"

#include "utils/Platform.h"
#include "windows/RegistryValue.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

std::string windowsVersionText()
{
	const wchar_t* key = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
	std::string product = windowsRegistryText(HKEY_LOCAL_MACHINE, key, L"ProductName");
	std::string version = windowsRegistryText(HKEY_LOCAL_MACHINE, key, L"DisplayVersion");
	if (version.empty())
		version = windowsRegistryText(HKEY_LOCAL_MACHINE, key, L"ReleaseId");
	const std::string build = windowsRegistryText(HKEY_LOCAL_MACHINE, key, L"CurrentBuildNumber");

	// Windows 11 keeps "Windows 10" in ProductName on some builds
	if (!build.empty() && std::atoi(build.c_str()) >= 22000 && product.rfind("Windows 10", 0) == 0)
		product.replace(0, 10, "Windows 11");

	std::string text = product.empty() ? "Windows" : product;
	if (!version.empty())
		text += " " + version;
	if (!build.empty())
		text += " (build " + build + ")";
	return text;
}

std::string windowsProcessorText()
{
	std::string name = windowsRegistryText(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
	if (name.empty())
	{
		const char* identifier = std::getenv("PROCESSOR_IDENTIFIER");
		if (identifier != nullptr)
			name = identifier;
	}
	if (name.empty())
		name = Utils::Platform::getArchString();

	SYSTEM_INFO info = {};
	GetSystemInfo(&info);
	if (info.dwNumberOfProcessors > 1)
		name += " (" + std::to_string(info.dwNumberOfProcessors) + " logical processors)";
	return name;
}

std::string windowsMemoryText()
{
	MEMORYSTATUSEX status = {};
	status.dwLength = sizeof(status);
	if (!GlobalMemoryStatusEx(&status))
		return "";

	const double gigabytes = status.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
	char text[64];
	if (std::fabs(gigabytes - std::round(gigabytes)) < 0.1)
		std::snprintf(text, sizeof(text), "%.0f GB", gigabytes);
	else
		std::snprintf(text, sizeof(text), "%.1f GB", gigabytes);
	return text;
}
