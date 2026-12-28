# Starts ES on Windows without MSYS2: its help, its rendering pages, then its first screen. The pictures go to screenshots/.
$ErrorActionPreference = 'Stop'
$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
$env:GALLIUM_DRIVER = 'llvmpipe'   # Mesa would else use Direct3D 12, that stops with the card of GitHub
$here = (Get-Location).Path
$pictures = "$here\screenshots"
$userHome = "$here\home é"   # as in the name of many users
New-Item -ItemType Directory -Force $pictures, $userHome | Out-Null

function Find-Logs { Get-ChildItem -Recurse $userHome, screen-test -Filter 'es_log.txt*' }

function Stop-WithLog($message) {
    if (Test-Path errors.txt) { Get-Content errors.txt | Write-Host }
    Find-Logs | ForEach-Object { Write-Host "== $_"; Get-Content $_ | Write-Host }
    # where it crashed, as Windows noted it
    Start-Sleep -Seconds 3
    Get-WinEvent -FilterHashtable @{ LogName = 'Application'; Id = 1000 } -MaxEvents 3 -ErrorAction SilentlyContinue |
        ForEach-Object { Write-Host $_.Message }
    throw $message
}

Add-Type -AssemblyName System.Drawing, System.Windows.Forms
function Save-Screen($name) {
    $screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    $picture = New-Object System.Drawing.Bitmap $screen.Width, $screen.Height
    [System.Drawing.Graphics]::FromImage($picture).CopyFromScreen($screen.Location, [System.Drawing.Point]::Empty, $screen.Size)
    $picture.Save("$pictures\$name.png")
}

$help = Start-Process dist\emulationstation.exe -ArgumentList '--help' -PassThru -Wait -RedirectStandardOutput help.txt
Get-Content help.txt | Select-Object -First 5
if ($help.ExitCode -ne 0 -or -not (Select-String -Quiet 'EmulationStation' help.txt)) { throw "--help: $($help.ExitCode)" }

# The archives of the emulators, as .7z, in a folder with an accent. Only with the libraries that ES has.
New-Item -ItemType Directory -Force "$userHome\out" | Out-Null
& screen-test\libs\bsdtar.exe --format 7zip -cf "$userHome\test.7z" help.txt
& screen-test\libs\bsdtar.exe -xf "$userHome\test.7z" -C "$userHome\out"
if ($LASTEXITCODE -ne 0 -or -not (Test-Path "$userHome\out\help.txt")) { throw 'An archive cannot be extracted' }

$common = "--home `"$userHome`" --windowed --resolution 1280 720 --debug"
$pages = Start-Process screen-test\emulationstation.exe -ArgumentList "$common --render-demo-capture `"$pictures`"" -PassThru -RedirectStandardError errors.txt
$null = $pages.Handle   # else its exit code is not kept
if (-not $pages.WaitForExit(120000)) { $pages.Kill(); Stop-WithLog 'The rendering pages never end' }
if ($pages.ExitCode -ne 0) { Stop-WithLog "The rendering pages: $($pages.ExitCode)" }
$count = (Get-ChildItem $pictures).Count
if ($count -eq 0) { Stop-WithLog 'No rendering page was written' }
Write-Host "$count rendering pages"

# a video, with the few plugins of VLC that ES has
$film = Start-Process screen-test\emulationstation.exe -ArgumentList "$common --video `"$here\film.mp4`"" -PassThru -RedirectStandardError errors.txt
$null = $film.Handle
Start-Sleep -Seconds 8
if ($film.HasExited) { Stop-WithLog "The video stopped by itself: $($film.ExitCode)" }
Save-Screen video
if (-not $film.WaitForExit(30000)) { $film.Kill(); Stop-WithLog 'The video never ends' }

# Without --home, as players start it: ES must find its folders by itself
$env:USERPROFILE = $userHome
$env:APPDATA = "$userHome\AppData\Roaming"
$env:LOCALAPPDATA = "$userHome\AppData\Local"
New-Item -ItemType Directory -Force $env:APPDATA, $env:LOCALAPPDATA | Out-Null

# $splash: a picture of a format whose library is only loaded when it is needed
function Show-FirstScreen($name, $seconds, $splash, $close) {
    $es = Start-Process screen-test\emulationstation.exe -ArgumentList "--windowed --resolution 1280 720 --debug --splash-image `"$here\$splash`"" -PassThru -RedirectStandardError errors.txt
    $null = $es.Handle
    Start-Sleep -Seconds $seconds
    if ($es.HasExited) { Stop-WithLog "ES stopped by itself: $($es.ExitCode)" }
    Save-Screen $name
    & $close $es
    if (-not $es.WaitForExit(20000)) { $es.Kill(); Stop-WithLog "${name}: ES does not close" }
    if ($es.ExitCode -ne 0) { Stop-WithLog "${name}: ES closed with $($es.ExitCode)" }
}

# In a folder where it cannot write, as Program Files, ES uses the folders of the user.
# The only button of its message is QUIT.
icacls screen-test /deny '*S-1-1-0:(WD,AD)' | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'The folder cannot be protected' }
Show-FirstScreen no-game 8 splash.webp {
    param($es)
    $null = (New-Object -ComObject WScript.Shell).AppActivate($es.Id)
    [System.Windows.Forms.SendKeys]::SendWait('{ENTER}')
}
icacls screen-test /remove:d '*S-1-1-0' | Out-Null
if (-not (Get-ChildItem -Recurse $env:LOCALAPPDATA -Filter es_log.txt)) { Stop-WithLog 'ES did not use the folders of the user' }
if (Test-Path screen-test\config) { throw 'ES wrote in a protected folder' }

# Else everything is with the program. Two games that do nothing, to see the theme.
foreach ($game in 'nes\Un été.nes', 'megadrive\Game.md') {
    New-Item -ItemType File -Force "screen-test\ROMs\$game" | Out-Null
}
Show-FirstScreen first-screen 20 splash.avif { param($es) $null = $es.CloseMainWindow() }
$logs = Find-Logs
foreach ($splash in 'splash.webp', 'splash.avif') {
    if (-not ($logs | Select-String -Quiet "TextureData::load .*$splash")) { throw "$splash was not shown" }
}
$unread = $logs | Select-String 'Failed to load image'
if ($unread) { throw "A picture cannot be read: $($unread[0].Line)" }
$log = 'screen-test\config\es_log.txt'
Get-Content $log | Write-Host
if (Select-String -Quiet 'No systems found' $log) { throw 'ES did not find the games' }
Get-ChildItem -Directory screen-test | ForEach-Object { Write-Host "folder $($_.Name)" }
