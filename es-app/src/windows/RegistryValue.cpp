#include "windows/RegistryValue.h"

#include "utils/StringUtil.h"
#include "windows/WindowsText.h"

#include <winreg.h>

std::string windowsRegistryText(HKEY root, const wchar_t* key, const wchar_t* name)
{
	HKEY handle = nullptr;
	if (RegOpenKeyExW(root, key, 0, KEY_READ, &handle) != ERROR_SUCCESS)
		return "";

	DWORD type = 0;
	DWORD size = 0;
	std::string result;
	if (RegQueryValueExW(handle, name, nullptr, &type, nullptr, &size) == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && size > 0)
	{
		std::wstring value(size / sizeof(wchar_t), L'\0');
		if (RegQueryValueExW(handle, name, nullptr, &type, reinterpret_cast<LPBYTE>(value.data()), &size) == ERROR_SUCCESS)
		{
			while (!value.empty() && value.back() == L'\0')
				value.pop_back();
			result = Windows::toUtf8(value);
		}
	}
	RegCloseKey(handle);
	return Utils::String::trim(result);
}
