#include "SystemStart.h"

#include "Log.h"
#include "PathsSystem.h"
#include "utils/Environment.h"
#include "utils/FileSystemUtil.h"

#include <winsock2.h>
#include <windows.h>

#include <array>
#include <cstdio>
#include <cstdlib>

// A program with a window has no console of its own: the texts of --help go to the one it was started
// from, unless they are already sent to a file.
static void useConsole()
{
	if (GetStdHandle(STD_OUTPUT_HANDLE) != nullptr || AttachConsole(ATTACH_PARENT_PROCESS) == FALSE)
		return;

	std::freopen("CONOUT$", "w", stdout);
	std::freopen("CONOUT$", "w", stderr);
}

// VLC cannot find its plugins by itself
static void findVideoPlugins()
{
	const std::string plugins = Utils::FileSystem::getParent(PathsSystem::program(".")) + "/runtime/libs/vlc";
	if (std::getenv("VLC_PLUGIN_PATH") == nullptr && Utils::FileSystem::isDirectory(plugins))
		Utils::setEnvironment("VLC_PLUGIN_PATH", plugins);
}

// "libvlc.dll+0x1234": the same place in the file whatever the start, for addr2line
static std::string placeInFile(DWORD64 address)
{
	HMODULE library = nullptr;
	std::array<char, 1024> file{};
	if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(address), &library) != 0)
		GetModuleFileNameA(library, file.data(), static_cast<DWORD>(file.size() - 1));

	std::array<char, 32> offset{};
	std::snprintf(offset.data(), offset.size(), "+0x%llx", address - reinterpret_cast<DWORD64>(library));
	return Utils::FileSystem::getFileName(Utils::FileSystem::getGenericPath(file.data())) + offset.data();
}

// Says in the log where ES crashed, whatever the thread: Windows does not tell it to signal()
static LONG WINAPI logCrash(EXCEPTION_POINTERS* crash)
{
	LOG(LogError) << "Crash " << std::hex << crash->ExceptionRecord->ExceptionCode << std::dec << " at";

	CONTEXT context = *crash->ContextRecord;
	for (int depth = 0; depth < 40 && context.Rip != 0; ++depth)
	{
		LOG(LogError) << "  " << placeInFile(context.Rip);

		DWORD64 base = 0;
		RUNTIME_FUNCTION* function = RtlLookupFunctionEntry(context.Rip, &base, nullptr);
		if (function == nullptr)   // it calls nothing: the stack starts with the address of its caller
		{
			context.Rip = *reinterpret_cast<const DWORD64*>(context.Rsp);
			context.Rsp += sizeof(DWORD64);
			continue;
		}
		void* handler = nullptr;
		DWORD64 frame = 0;
		RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, context.Rip, function, &context, &handler, &frame, nullptr);
	}

	Log::flush();
	return EXCEPTION_CONTINUE_SEARCH;   // Windows then notes it too, and stops ES
}

void SystemStart::prepare()
{
	SetUnhandledExceptionFilter(logCrash);
	useConsole();
	findVideoPlugins();

	// The network, until ES stops
	WSADATA data;
	WSAStartup(MAKEWORD(2, 2), &data);
}
