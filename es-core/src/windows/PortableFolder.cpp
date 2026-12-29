#include "windows/PortableFolder.h"

#include "PathsSystem.h"
#include "utils/FileSystemUtil.h"
#include "windows/WindowsText.h"

#include <windows.h>

static bool canWriteIn(const std::string& path)
{
	const std::wstring name = Windows::toUtf16(path + "/.es-write-test");
	const HANDLE file = CreateFileW(name.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return false;
	CloseHandle(file);
	return true;
}

static std::string findFolder()
{
	const std::string own = Utils::FileSystem::getParent(PathsSystem::program(""));
	return !own.empty() && canWriteIn(own) ? own : "";
}

const std::string& Windows::portableFolder()
{
	static const std::string found = findFolder();
	return found;
}
