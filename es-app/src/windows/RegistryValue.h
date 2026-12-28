#pragma once

#include <windows.h>

#include <string>

// A text value of the registry, trimmed; empty when the key or the value is missing.
std::string windowsRegistryText(HKEY root, const wchar_t* key, const wchar_t* name);
