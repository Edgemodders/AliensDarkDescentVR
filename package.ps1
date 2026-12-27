# Makes dist\AliensDarkDescentGameSteam-Win64-Shipping.zip, which UEVR's "Import Config" button accepts. The zip must be named after the game's exe.
#   package.ps1          makes the zip from the profile folder
#   package.ps1 -Check   only checks that the zip in dist holds exactly what is in the profile folder
param([switch]$Check)
$ErrorActionPreference = 'Stop'
$profileDir = Join-Path $PSScriptRoot 'profile'
$dist = Join-Path $PSScriptRoot 'dist'
$zip = Join-Path $dist 'AliensDarkDescentGameSteam-Win64-Shipping.zip'
if (-not $Check) {
    New-Item -ItemType Directory -Force $dist | Out-Null
    Compress-Archive -Path (Join-Path $profileDir '*') -DestinationPath $zip -Force
    "Made $zip"
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$in = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    $zipped = @{}; $sha = [Security.Cryptography.SHA256]::Create()
    foreach ($e in $in.Entries) { if ($e.Name) { $s = $e.Open(); $zipped[$e.FullName.Replace('/', '\')] = [BitConverter]::ToString($sha.ComputeHash($s)).Replace('-', ''); $s.Dispose() } }
} finally { $in.Dispose() }
$files = @(Get-ChildItem -LiteralPath $profileDir -Recurse -File)
$wrong = @($files | Where-Object { $zipped[$_.FullName.Substring($profileDir.Length + 1)] -ne (Get-FileHash -LiteralPath $_.FullName).Hash })
if ($wrong -or $files.Count -ne $zipped.Count) { "The zip does not match the profile folder: run package.ps1. $($wrong.Name -join ', ')"; exit 1 }
"The zip matches the profile folder ($($files.Count) files)"
