# Starts ES on Windows without MSYS2: its help, its rendering pages, then its first screen. The pictures go to screenshots/.
$ErrorActionPreference = 'Stop'
$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
$env:GALLIUM_DRIVER = 'llvmpipe'   # Mesa would else use Direct3D 12, that stops with the card of GitHub
$here = (Get-Location).Path
$pictures = "$here\screenshots"
$userHome = "$here\home é"   # as in the name of many users
New-Item -ItemType Directory -Force $pictures, $userHome | Out-Null

function Stop-WithLog($message) {
    if (Test-Path errors.txt) { Get-Content errors.txt | Write-Host }
    Get-ChildItem -Recurse $userHome -Filter 'es_log.txt*' | ForEach-Object { Write-Host "== $_"; Get-Content $_ | Write-Host }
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

function Show-FirstScreen($name, $seconds) {
    $es = Start-Process screen-test\emulationstation.exe -ArgumentList $common -PassThru -RedirectStandardError errors.txt
    $null = $es.Handle
    Start-Sleep -Seconds $seconds
    if ($es.HasExited) { Stop-WithLog "ES stopped by itself: $($es.ExitCode)" }
    Save-Screen $name
    $null = $es.CloseMainWindow()
    if (-not $es.WaitForExit(20000)) { $es.Kill(); Stop-WithLog 'ES does not close' }
}

Show-FirstScreen no-game 8

# two games that do nothing, to see the theme
foreach ($game in 'nes\Un été.nes', 'megadrive\Game.md') {
    New-Item -ItemType File -Force "$userHome\ROMs\$game" | Out-Null
}
Show-FirstScreen first-screen 20
Get-ChildItem -Recurse $userHome -Filter 'es_log.txt' | ForEach-Object { Get-Content $_ | Write-Host }
