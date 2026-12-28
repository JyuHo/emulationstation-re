// The detached helper of the Windows updates. It waits for ES to close (emulationstation.exe is locked while it
// runs), runs the installer silently in the same folder, then starts ES again.
#include "windows/updates/UpdateInstallerHelper.h"

#include "LocaleES.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"
#include "windows/WindowsText.h"

#include <windows.h>

#include <array>
#include <string>

namespace
{
	const char* SCRIPT_FILE = "install-update.ps1";
	const char* LOG_FILE = "update.log";
	const char* SETUP_LOG_FILE = "install.log";

	std::string preferred(const std::string& path)
	{
		return Utils::FileSystem::getPreferredPath(path);
	}

	std::string quotePowerShell(const std::string& text)
	{
		std::string quoted;
		quoted.reserve(text.size() + 8);
		for (const char letter : text)
		{
			quoted += letter;
			if (letter == '\'')
				quoted += '\'';
		}
		return quoted;
	}

	std::string helperScript(const std::string& appDir, const std::string& setup, const std::string& exe, const std::string& log, const std::string& setupLog)
	{
		const std::string script = R"PS($ErrorActionPreference = 'Stop'
$EsPid = @PID@
$AppDir = '@APPDIR@'
$Setup = '@SETUP@'
$Exe = '@EXE@'
$Log = '@LOG@'
$SetupLog = '@SETUPLOG@'

function Write-Log([string]$Message) {
    try { Add-Content -LiteralPath $Log -Value ((Get-Date -Format 'yyyy-MM-dd HH:mm:ss') + ' ' + $Message) -Encoding UTF8 } catch {}
}

Write-Log "Waiting for EmulationStation $EsPid to close"
$deadline = (Get-Date).AddSeconds(60)
while ((Get-Date) -lt $deadline -and $null -ne (Get-Process -Id $EsPid -ErrorAction SilentlyContinue)) {
    Start-Sleep -Milliseconds 100
}
if ($null -ne (Get-Process -Id $EsPid -ErrorAction SilentlyContinue)) {
    Write-Log "EmulationStation did not close; giving up"
    exit 1
}

Write-Log "Running the installer of EmulationStation"
$Code = -1
try {
    $InstallerArgs = @(
        ('/DIR="' + $AppDir + '"'),
        '/VERYSILENT',
        '/SUPPRESSMSGBOXES',
        '/NORESTART',
        ('/LOG="' + $SetupLog + '"')
    )
    $Process = Start-Process -FilePath $Setup -ArgumentList $InstallerArgs -Wait -PassThru
    $Code = $Process.ExitCode
} catch {
    Write-Log ("The installer could not run: " + $_.Exception.Message)
}
Write-Log "Installer exit code: $Code"
if ($Code -eq 0) {
    try { Remove-Item -LiteralPath $Setup -Force -ErrorAction SilentlyContinue } catch {}
}

if (Test-Path -LiteralPath $Exe) {
    Write-Log "Starting EmulationStation"
    try {
        $Started = Start-Process -FilePath $Exe -WorkingDirectory $AppDir -PassThru
        Write-Log ("Started EmulationStation " + $Started.Id)
        $windowDeadline = (Get-Date).AddSeconds(15)
        while ((Get-Date) -lt $windowDeadline) {
            $Started.Refresh()
            if ($Started.MainWindowHandle -ne [IntPtr]::Zero) { break }
            Start-Sleep -Milliseconds 200
        }
        if ($Started.MainWindowHandle -ne [IntPtr]::Zero) {
            try { (New-Object -ComObject WScript.Shell).AppActivate($Started.Id) | Out-Null } catch {}
        }
    } catch {
        Write-Log ("EmulationStation could not start: " + $_.Exception.Message)
    }
} else {
    Write-Log "No emulationstation.exe to start after the update"
}
)PS";
		std::string filled = script;
		const std::pair<const char*, std::string> values[] = {
			{ "@PID@", std::to_string(GetCurrentProcessId()) },
			{ "@APPDIR@", quotePowerShell(appDir) },
			{ "@SETUP@", quotePowerShell(setup) },
			{ "@EXE@", quotePowerShell(exe) },
			{ "@LOG@", quotePowerShell(log) },
			{ "@SETUPLOG@", quotePowerShell(setupLog) },
		};
		for (const auto& [name, value] : values)
		{
			const size_t place = filled.find(name);
			if (place != std::string::npos)
				filled.replace(place, std::char_traits<char>::length(name), value);
		}
		return filled;
	}
}   // namespace

bool startUpdateInstaller(const std::string& appDir, const std::string& setup, const std::string& exe, const std::string& folder, std::string& error)
{
	const std::string file = folder + "/" + SCRIPT_FILE;
	const std::string log = preferred(folder + "/" + LOG_FILE);
	const std::string setupLog = preferred(folder + "/" + SETUP_LOG_FILE);
	Utils::FileSystem::removeFile(log);
	Utils::FileSystem::removeFile(setupLog);
	// UTF-8 with a BOM: Windows PowerShell 5 reads it as UTF-8, accents included
	Utils::FileSystem::writeAllText(file, "\xEF\xBB\xBF" + helperScript(appDir, setup, exe, log, setupLog));
	if (!Utils::FileSystem::exists(file))
	{
		error = _("Cannot start the update installer");
		return false;
	}

	std::array<wchar_t, 32768> system{};
	const UINT length = GetSystemDirectoryW(system.data(), static_cast<UINT>(system.size()));
	std::wstring powershell = length > 0 && length < system.size() ? std::wstring(system.data(), length) : L"C:\\Windows\\System32";
	powershell += L"\\WindowsPowerShell\\v1.0\\powershell.exe";
	const std::wstring arguments = L"\"" + powershell + L"\" -NoProfile -NonInteractive -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + Windows::toUtf16(preferred(file)) + L"\"";
	std::wstring command = arguments;

	STARTUPINFOW startup = {};
	startup.cb = sizeof(startup);
	startup.dwFlags = STARTF_USESHOWWINDOW;
	startup.wShowWindow = SW_HIDE;
	PROCESS_INFORMATION process = {};
	if (!CreateProcessW(powershell.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process))
	{
		LOG(LogError) << "Updates: cannot start PowerShell: " << GetLastError();
		error = _("Cannot start the update installer");
		return false;
	}
	// ES is in front: the helper may bring the new ES in front once it has started
	AllowSetForegroundWindow(process.dwProcessId);
	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);
	return true;
}
