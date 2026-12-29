# Installs the dependencies of EmulationStation that the setup downloaded, in one elevated process.
# Called by installer.iss after a single runas request. The manifest has one tab-separated line per package:
# id, path, arguments, extraction folder (only for DirectX). The result has one "id|code" line per package.
param(
    [Parameter(Mandatory = $true)][string] $Manifest,
    [Parameter(Mandatory = $true)][string] $Result
)

$ErrorActionPreference = 'Stop'

function Test-MicrosoftSignature {
    param([string] $File)
    try {
        $signature = Get-AuthenticodeSignature -LiteralPath $File -ErrorAction Stop
        return $signature.Status -eq 'Valid' -and
            $null -ne $signature.SignerCertificate -and
            $signature.SignerCertificate.Subject -match 'O=Microsoft Corporation'
    } catch {
        return $false
    }
}

function Invoke-Silent {
    param([string] $File, [string] $Arguments)
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = $File
    $info.Arguments = $Arguments
    $info.WorkingDirectory = [System.IO.Path]::GetDirectoryName($File)
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $process = [System.Diagnostics.Process]::Start($info)
    $process.WaitForExit()
    return $process.ExitCode
}

$entries = @()
foreach ($line in (Get-Content -LiteralPath $Manifest)) {
    if ($line.Trim() -ne '') {
        $entries += ,($line -split "`t", 4)
    }
}

$lines = New-Object System.Collections.Generic.List[string]
foreach ($parts in $entries) {
    $id = $parts[0]
    $path = $parts[1]
    $arguments = ''
    $extract = ''
    if ($parts.Count -gt 2) { $arguments = $parts[2] }
    if ($parts.Count -gt 3) { $extract = $parts[3] }
    $code = -1
    try {
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            $code = -2
        } elseif (-not (Test-MicrosoftSignature $path)) {
            $code = -5
        } elseif ($id -eq 'directx') {
            if ($extract -eq '') {
                $code = -4
            } else {
                if (Test-Path -LiteralPath $extract) {
                    Remove-Item -LiteralPath $extract -Recurse -Force -ErrorAction SilentlyContinue
                }
                New-Item -ItemType Directory -Force -Path $extract | Out-Null
                $extractCode = Invoke-Silent $path ('/Q /T:"' + $extract + '"')
                $setup = Join-Path $extract 'DXSETUP.exe'
                if ($extractCode -ne 0) {
                    $code = $extractCode
                } elseif (-not (Test-Path -LiteralPath $setup -PathType Leaf)) {
                    $code = -4
                } elseif (-not (Test-MicrosoftSignature $setup)) {
                    $code = -6
                } else {
                    # The antivirus can still scan the CAB files just extracted; let it finish, and retry once.
                    Start-Sleep -Seconds 3
                    $code = Invoke-Silent $setup '/silent'
                    if ($code -ne 0 -and $code -ne 3010 -and $code -ne 1638) {
                        Start-Sleep -Seconds 5
                        $code = Invoke-Silent $setup '/silent'
                    }
                }
            }
        } else {
            $code = Invoke-Silent $path $arguments
        }
    } catch {
        $code = -3
    }
    $lines.Add($id + '|' + $code)
}

Set-Content -LiteralPath $Result -Value $lines -Encoding ASCII
