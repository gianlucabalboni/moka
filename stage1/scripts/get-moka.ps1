$ErrorActionPreference = "Stop"

$Repo = "gianlucabalboni/moka"
$Pkg = "moka-windows-x86_64"
$Archive = "$Pkg.zip"
$Url = "https://github.com/$Repo/releases/latest/download/$Archive"
$TmpDir = Join-Path ([System.IO.Path]::GetTempPath()) ("moka-install-" + [System.Guid]::NewGuid().ToString("N"))

New-Item -ItemType Directory -Force -Path $TmpDir | Out-Null
try {
    $ZipPath = Join-Path $TmpDir $Archive
    Write-Host "Downloading $Url..."
    Invoke-WebRequest -Uri $Url -OutFile $ZipPath
    Expand-Archive -Path $ZipPath -DestinationPath $TmpDir -Force
    & (Join-Path (Join-Path $TmpDir $Pkg) "install.ps1")
} finally {
    if (Test-Path $TmpDir) {
        Remove-Item -Recurse -Force $TmpDir
    }
}
