# Tests install.ps1 in a temporary folder. The real UEVR profile is not touched.
$ErrorActionPreference = 'Stop'
$script = Join-Path $PSScriptRoot '..\install.ps1'
$root = Join-Path ([IO.Path]::GetTempPath()) ("ddvr test " + [guid]::NewGuid()) # a space, as in many user names
$target = Join-Path $root 'AliensDarkDescentGameSteam-Win64-Shipping'
$bad = 0
function Check($what, $ok) { "{0} {1}" -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $what; if (-not $ok) { $script:bad++ } }
function Run { $out = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $script -ProfileRoot $root @args; [pscustomobject]@{ Text = $out -join "`n"; Code = $LASTEXITCODE } }
function Backups { @(Get-ChildItem (Join-Path $root 'DarkDescentVR-backups') -Directory -ErrorAction SilentlyContinue).Count }
try {
    $r = Run -Check; Check 'a check changes nothing' ($r.Code -eq 0 -and $r.Text -match 'not installed' -and -not (Test-Path $root))
    $r = Run; Check 'a first install' ($r.Code -eq 0 -and (Test-Path "$target\plugins\dark_descent_mouse.dll") -and (Test-Path "$target\config.txt") -and (Backups) -eq 0)
    $r = Run -Check; Check 'the check sees it' (($r.Text -split 'same as in this folder').Count -eq 3)
    Set-Content "$target\plugins\dark_descent_mouse.ini" 'mine'; Set-Content "$target\config.txt" 'mine'; Set-Content "$target\scripts\dark_descent_vr.lua" 'old'
    $r = Run; Check 'an update renews the code and keeps the settings' ($r.Code -eq 0 -and (Get-Content "$target\config.txt") -eq 'mine' -and (Get-Content "$target\plugins\dark_descent_mouse.ini") -eq 'mine' -and (Get-Item "$target\scripts\dark_descent_vr.lua").Length -gt 1000)
    Check 'and makes a backup' ((Backups) -eq 1)
    $r = Run -ResetSettings; Check 'settings can be reset' ($r.Code -eq 0 -and (Get-Content "$target\config.txt" -TotalCount 1) -ne 'mine')
    $r = Run -Uninstall; Check 'uninstall removes it and keeps a backup' ($r.Code -eq 0 -and -not (Test-Path $target) -and (Backups) -eq 3)
    New-Item -ItemType Directory $target | Out-Null; Set-Content "$target\config.txt" 'another profile'; Set-Content "$target\cameras.txt" 'theirs'
    $r = Run; Check 'another profile is backed up, and its own files stay' ($r.Code -eq 0 -and (Get-Content "$target\config.txt" -TotalCount 1) -ne 'another profile' -and (Backups) -eq 4 -and (Test-Path "$target\cameras.txt"))
} finally { if (Test-Path $root) { Remove-Item -LiteralPath $root -Recurse -Force } }
if ($bad) { "$bad failed"; exit 1 } else { 'ALL PASSED' }
