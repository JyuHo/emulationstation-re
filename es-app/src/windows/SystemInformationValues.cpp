// The operating system, processor and memory, as Windows tells them to the information page.
#include "windows/SystemInformationValues.h"

#include "es_rust_windows_information.h"
#include "utils/Platform.h"
#include "utils/RustText.h"
#include "windows/RegistryValue.h"

#include <windows.h>

#include <cstdlib>
#include <string>

using Utils::RustText::append;
using Utils::RustText::view;

std::string windowsVersionText()
{
	const wchar_t* key = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
	const std::string product = windowsRegistryText(HKEY_LOCAL_MACHINE, key, L"ProductName");
	std::string version = windowsRegistryText(HKEY_LOCAL_MACHINE, key, L"DisplayVersion");
	if (version.empty())
		version = windowsRegistryText(HKEY_LOCAL_MACHINE, key, L"ReleaseId");
	const std::string build = windowsRegistryText(HKEY_LOCAL_MACHINE, key, L"CurrentBuildNumber");

	std::string text;
	es_windows_version_text(view(product), view(version), view(build), &text, append);
	return text;
}

std::string windowsProcessorText()
{
	const std::string name = windowsRegistryText(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
	std::string identifier;
	if (name.empty())
	{
		const char* value = std::getenv("PROCESSOR_IDENTIFIER");
		if (value != nullptr)
			identifier = value;
	}
	const std::string architecture = Utils::Platform::getArchString();

	SYSTEM_INFO info = {};
	GetSystemInfo(&info);
	std::string text;
	es_windows_processor_text(view(name), view(identifier), view(architecture), info.dwNumberOfProcessors, &text, append);
	return text;
}

std::string windowsMemoryText()
{
	MEMORYSTATUSEX status = {};
	status.dwLength = sizeof(status);
	if (!GlobalMemoryStatusEx(&status))
		return "";

	std::string text;
	es_windows_memory_text(status.ullTotalPhys, &text, append);
	return text;
}
