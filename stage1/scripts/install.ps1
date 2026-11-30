$ErrorActionPreference = "Stop"

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$InstallDir = Join-Path $env:LOCALAPPDATA "Programs\Moka"

if (-not (Test-Path (Join-Path $ScriptDir "mokac.exe"))) {
    Write-Error "Run install.ps1 from the extracted Moka Windows release directory."
    exit 1
}

New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null
Copy-Item -Force (Join-Path $ScriptDir "mokac.exe") (Join-Path $InstallDir "mokac.exe")
if (Test-Path (Join-Path $InstallDir "std")) { Remove-Item -Recurse -Force (Join-Path $InstallDir "std") }
if (Test-Path (Join-Path $InstallDir "runtime")) { Remove-Item -Recurse -Force (Join-Path $InstallDir "runtime") }
Copy-Item -Recurse -Force (Join-Path $ScriptDir "std") (Join-Path $InstallDir "std")
Copy-Item -Recurse -Force (Join-Path $ScriptDir "runtime") (Join-Path $InstallDir "runtime")

$UserPath = [Environment]::GetEnvironmentVariable("Path", "User")
if (-not ($UserPath -split ";" | Where-Object { $_ -eq $InstallDir })) {
    $NewPath = if ([string]::IsNullOrEmpty($UserPath)) { $InstallDir } else { "$UserPath;$InstallDir" }
    [Environment]::SetEnvironmentVariable("Path", $NewPath, "User")
    Write-Host "Added '$InstallDir' to your User PATH. Restart your terminal to use 'mokac'."
}

Write-Host "Installed mokac.exe to $InstallDir"
