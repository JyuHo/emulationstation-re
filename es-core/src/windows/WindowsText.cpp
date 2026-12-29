#include "windows/WindowsText.h"

#include <windows.h>

std::string Windows::toUtf8(const std::wstring& text)
{
	const int length = static_cast<int>(text.size());
	std::string result(WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr), 0);
	WideCharToMultiByte(CP_UTF8, 0, text.data(), length, result.data(), static_cast<int>(result.size()), nullptr, nullptr);
	return result;
}

std::wstring Windows::toUtf16(const std::string& text)
{
	const int length = static_cast<int>(text.size());
	std::wstring result(MultiByteToWideChar(CP_UTF8, 0, text.data(), length, nullptr, 0), 0);
	MultiByteToWideChar(CP_UTF8, 0, text.data(), length, result.data(), static_cast<int>(result.size()));
	return result;
}
