#include "utils/PlatformPower.h"

#include "Log.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <windows.h>

#include <array>

namespace Utils
{
	namespace Platform
	{
		static int shutdown(const char* what)
		{
			std::string output;
			const std::array<EsText, 4> command = { RustText::view("shutdown"), RustText::view(what), RustText::view("/t"), RustText::view("0") };
			return es_program_run({ command.data(), command.size() }, true, &output, RustText::append);
		}

		int runShutdownCommand()
		{
			return shutdown("/s");
		}

		int runRestartCommand()
		{
			return shutdown("/r");
		}

		void startAgain(char*[])
		{
			std::array<wchar_t, 32768> file{};
			GetModuleFileNameW(nullptr, file.data(), static_cast<DWORD>(file.size()));

			STARTUPINFOW start = {};
			start.cb = sizeof(start);
			PROCESS_INFORMATION process = {};
			if (!CreateProcessW(file.data(), GetCommandLineW(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &process))
			{
				LOG(LogError) << "EmulationStation: restart failed: " << GetLastError();
				return;
			}
			// Windows only lets a new program take the keyboard if the previous one allows it
			if (!AllowSetForegroundWindow(process.dwProcessId))
				LOG(LogDebug) << "EmulationStation: the new one cannot take the keyboard: " << GetLastError();
			CloseHandle(process.hThread);
			CloseHandle(process.hProcess);
		}
	}   // namespace Platform
}   // namespace Utils
