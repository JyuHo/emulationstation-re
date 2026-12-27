#pragma once
#ifndef ES_CORE_WINDOWS_TEXT_H
#define ES_CORE_WINDOWS_TEXT_H

#include <string>

// The texts of ES are in UTF-8, those of Windows in UTF-16.
namespace Windows
{
	std::string toUtf8(const std::wstring& text);
	std::wstring toUtf16(const std::string& text);
}   // namespace Windows

#endif   // ES_CORE_WINDOWS_TEXT_H
