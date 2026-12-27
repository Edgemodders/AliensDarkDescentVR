<#
Installs, updates or removes the Aliens: Dark Descent VR profile for UEVR. The game's own files are never touched.

  powershell -ExecutionPolicy Bypass -File install.ps1                  install, or update and keep your settings
  powershell -ExecutionPolicy Bypass -File install.ps1 -ResetSettings   the same, with this mod's default settings
  powershell -ExecutionPolicy Bypass -File install.ps1 -Uninstall       remove it
  powershell -ExecutionPolicy Bypass -File install.ps1 -Check           only say what is installed; changes nothing

What was there before is always kept in %APPDATA%\UnrealVRMod\DarkDescentVR-backups. Exit code 0 means it worked.
#>
param([switch]$ResetSettings, [switch]$Uninstall, [switch]$Check, [string]$ProfileRoot = (Join-Path $env:APPDATA 'UnrealVRMod'))
$ErrorActionPreference = 'Stop'
$name = 'AliensDarkDescentGameSteam-Win64-Shipping' # UEVR finds the profile by the name of the game's exe
$source = Join-Path $PSScriptRoot 'profile'
$target = Join-Path $ProfileRoot $name
$code = 'plugins\dark_descent_mouse.dll', 'scripts\dark_descent_vr.lua'
$settings = 'config.txt', 'plugins\dark_descent_mouse.ini'

function Test-Same($file) {
    $there = Join-Path $target $file
    (Test-Path -LiteralPath $there) -and (Get-FileHash -LiteralPath $there).Hash -eq (Get-FileHash -LiteralPath (Join-Path $source $file)).Hash
}
function Backup-Profile {
    if (-not (Test-Path -LiteralPath $target)) { return }
    $to = Join-Path $ProfileRoot ('DarkDescentVR-backups\' + (Get-Date -Format 'yyyy-MM-dd_HH-mm-ss-fff'))
    New-Item -ItemType Directory -Force $to | Out-Null
    Copy-Item -Path (Join-Path $target '*') -Destination $to -Recurse -Force
    Write-Output "Backup: $to"
}

if ($Check) {
    Write-Output "Profile: $target"
    foreach ($f in $code) { Write-Output ("{0}: {1}" -f $f, $(if (Test-Same $f) { 'same as in this folder' } elseif (Test-Path -LiteralPath (Join-Path $target $f)) { 'another version' } else { 'not installed' })) }
    foreach ($f in $settings) { Write-Output ("{0}: {1}" -f $f, $(if (Test-Path -LiteralPath (Join-Path $target $f)) { 'there' } else { 'not installed' })) }
    exit 0
}

$running = Get-Process -Name $name, 'UEVRInjector' -ErrorAction SilentlyContinue
if ($running) { Write-Output "Close these first, then run this again: $(($running.Name | Sort-Object -Unique) -join ', ')"; exit 1 }

if ($Uninstall) {
    if (-not (Test-Path -LiteralPath $target)) { Write-Output 'It is not installed.'; exit 0 }
    Backup-Profile
    Remove-Item -LiteralPath $target -Recurse -Force
    Write-Output "Removed: $target"
    exit 0
}

# An update keeps the player's settings. Another profile for this game is not ours, so its config.txt is replaced.
$ours = Test-Path -LiteralPath (Join-Path $target 'plugins\dark_descent_mouse.ini')
Backup-Profile
foreach ($f in $code + $settings) {
    if ($ours -and -not $ResetSettings -and $settings -contains $f -and (Test-Path -LiteralPath (Join-Path $target $f))) { Write-Output "Kept your $f"; continue }
    $to = Join-Path $target $f
    New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
    Copy-Item -LiteralPath (Join-Path $source $f) -Destination $to -Force
}
$bad = $code | Where-Object { -not (Test-Same $_) }
if ($bad) { Write-Output "Did not arrive: $($bad -join ', ')"; exit 2 }
Write-Output "Installed: $target"
Write-Output 'Next: start SteamVR, start the game, choose OpenXR in UEVR and click Inject. See INSTALL.md.'
