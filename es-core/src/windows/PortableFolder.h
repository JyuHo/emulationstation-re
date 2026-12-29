#pragma once
#ifndef ES_CORE_WINDOWS_PORTABLE_FOLDER_H
#define ES_CORE_WINDOWS_PORTABLE_FOLDER_H

#include <string>

namespace Windows
{
	// The folder of emulationstation.exe, empty if ES cannot write in it
	const std::string& portableFolder();
}   // namespace Windows

#endif   // ES_CORE_WINDOWS_PORTABLE_FOLDER_H
