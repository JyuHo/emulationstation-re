# Installs ES without a window, starts it, updates it, then removes it: the files of the user must stay.
param([Parameter(Mandatory)] [string] $Setup)
$ErrorActionPreference = 'Stop'
$app = 'C:\ES-RE try'
$roms = 'C:\Jeux d''été & co'

function Invoke-Quietly($program, $arguments) {
    $process = Start-Process $program -ArgumentList $arguments -PassThru
    if (!$process.WaitForExit(300000)) { throw "$program does not stop" }
    if ($process.ExitCode -ne 0) {
        if (Test-Path setup.log) { Get-Content setup.log -Tail 60 | Write-Host }
        throw "$program stopped with $($process.ExitCode)"
    }
}
function Assert-True($condition, $what) {
    if (!$condition) { throw "Failed: $what" }
    Write-Host "OK: $what"
}
function Assert-DependencyPlan($log) {
    $sys = Join-Path $env:SystemRoot 'System32'
    $wow = Join-Path $env:SystemRoot 'SysWOW64'
    function Has($folder, $first, $second) {
        (Test-Path (Join-Path $folder $first)) -and (Test-Path (Join-Path $folder $second))
    }
    $expected = [ordered]@{
        'directx'    = ((Has $sys 'd3dx9_43.dll' 'XAudio2_7.dll') -and (Has $wow 'd3dx9_43.dll' 'XAudio2_7.dll'))
        'vc2010-x64' = (Has $sys 'msvcr100.dll' 'msvcp100.dll')
        'vc2010-x86' = (Has $wow 'msvcr100.dll' 'msvcp100.dll')
        'vc2012-x64' = (Has $sys 'msvcr110.dll' 'msvcp110.dll')
        'vc2012-x86' = (Has $wow 'msvcr110.dll' 'msvcp110.dll')
        'vc2013-x64' = (Has $sys 'msvcr120.dll' 'msvcp120.dll')
        'vc2013-x86' = (Has $wow 'msvcr120.dll' 'msvcp120.dll')
        'vc2022-x64' = (Has $sys 'vcruntime140.dll' 'msvcp140.dll')
        'vc2022-x86' = (Has $wow 'vcruntime140.dll' 'msvcp140.dll')
    }
    $text = Get-Content $log -Raw
    Assert-True ($text -match 'Dependencies: task=not selected') 'the dependencies task is not selected with /TASKS=desktopicon'
    Assert-True ($text -notmatch 'Dependencies: installing ') 'no dependency is installed with /TASKS=desktopicon'
    foreach ($id in $expected.Keys) {
        $state = 'missing'
        if ($expected[$id]) { $state = 'installed' }
        Assert-True ($text -match ('Dependency ' + [regex]::Escape($id) + ': ' + $state)) "the installer detects $id ($state)"
    }
}
$watched = @(
    'System32\vcruntime140.dll', 'System32\msvcp140.dll', 'SysWOW64\vcruntime140.dll', 'SysWOW64\msvcp140.dll',
    'System32\msvcr100.dll', 'SysWOW64\msvcr100.dll', 'System32\d3dx9_43.dll', 'SysWOW64\XAudio2_7.dll'
)
$watchedBefore = @{}
foreach ($file in $watched) { $watchedBefore[$file] = Test-Path (Join-Path $env:SystemRoot $file) }

$install = "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /TASKS=desktopicon /LOG=setup.log `"/DIR=$app`""
Invoke-Quietly $Setup "$install `"/ROMS=$roms`""
Assert-DependencyPlan 'setup.log'
$settings = "$app\config\es_settings.cfg"
[xml] $written = Get-Content $settings -Encoding UTF8
$chosen = @($written.config.string)
Assert-True ($chosen.Count -eq 1 -and $chosen[0].name -eq 'RomsFolder') 'only the chosen folder is in the settings'
Assert-True ($chosen[0].value -eq $roms.Replace('\', '/')) 'the folder of the games is the chosen one'
Assert-True (Test-Path "$roms\EmulationStation-RE.txt") 'a note in the games folder tells where to put the games'
Assert-True (Test-Path "$([Environment]::GetFolderPath('Desktop'))\EmulationStation-RE.lnk") 'the shortcut is on the desktop'
Assert-True ((Test-Path "$app\runtime\emulationstation.exe") -eq $false -and (Test-Path "$app\runtime\runtime.manifest") -and (Test-Path "$app\runtime\data\es_systems.cfg") -and (Test-Path "$app\runtime\data\rom_folders.txt") -and (Test-Path "$app\runtime\libs\bsdtar.exe")) 'the runtime folder holds the libraries, the data and bsdtar'
Invoke-Quietly "$app\emulationstation.exe" '--help'

# an update keeps what the user has and removes the old program folders
$before = Get-Content $settings -Raw
New-Item -ItemType Directory -Force "$app\library\saves\snes", "$app\emulators\standalone\a", "$app\libs", "$app\data" | Out-Null
Set-Content "$app\library\saves\snes\game.srm", "$app\emulators\standalone\a\a.exe" 'mine'
Set-Content "$app\runtime\old.dll", "$app\libs\old.dll", "$app\data\old.txt" 'old'
Invoke-Quietly $Setup $install
Assert-DependencyPlan 'setup.log'
Assert-True ((Get-Content $settings -Raw) -eq $before) 'the update keeps the settings'
Assert-True (!(Test-Path "$app\runtime\old.dll") -and !(Test-Path "$app\libs") -and !(Test-Path "$app\data")) 'the update removes the old program files'

Invoke-Quietly "$app\unins000.exe" '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART'
for ($wait = 0; $wait -lt 30 -and ((Test-Path "$app\unins000.exe") -or (Test-Path "$app\emulationstation.exe")); $wait++) { Start-Sleep 1 }   # it goes on from a copy
Assert-True (!(Test-Path "$app\emulationstation.exe") -and !(Test-Path "$app\runtime")) 'the program is removed'
Assert-True (!(Test-Path "$([Environment]::GetFolderPath('Desktop'))\EmulationStation-RE.lnk")) 'the shortcut is removed'
Assert-True ((Test-Path "$app\library\saves\snes\game.srm") -and (Test-Path "$app\emulators\standalone\a\a.exe") -and (Test-Path $settings)) 'the files of the user stay'
Assert-True (Test-Path "$roms\EmulationStation-RE.txt") 'the folder of the games that the player chose stays'
foreach ($file in $watched) {
    Assert-True ((Test-Path (Join-Path $env:SystemRoot $file)) -eq $watchedBefore[$file]) "uninstall leaves $file as it was"
}
