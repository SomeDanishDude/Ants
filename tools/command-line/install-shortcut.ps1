# Creates (or replaces) the "Ant Colony" shortcut on the Desktop, pointing at the published game
# AntColony\dist\AntColony.exe. The icon comes from the exe itself. Release builds run this with
# -OnlyIfMissing, so the shortcut comes back by itself if it was deleted.
param([switch]$OnlyIfMissing)
$ErrorActionPreference = 'Stop'
$exe = Join-Path $PSScriptRoot '..\..\AntColony\dist\AntColony.exe'
if (-not (Test-Path $exe)) { throw "Not published yet: $exe (build Release first)" }
$exe = (Resolve-Path $exe).Path

$desktop = [Environment]::GetFolderPath('Desktop')
$lnkPath = Join-Path $desktop 'Ant Colony.lnk'
if ($OnlyIfMissing -and (Test-Path $lnkPath)) { exit 0 }
$shell = New-Object -ComObject WScript.Shell
$lnk = $shell.CreateShortcut($lnkPath)
$lnk.TargetPath = $exe
$lnk.Arguments = ''
$lnk.IconLocation = "$exe,0"
$lnk.WorkingDirectory = Split-Path $exe
$lnk.Description = 'Ant Colony - a living ant farm simulation'
$lnk.Save()
Write-Host "Shortcut created: $lnkPath -> $exe"
