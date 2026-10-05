# Creates (or replaces) the "Ant Colony" shortcut on the Desktop, pointing at the published game
# AntColony\dist\AntColony.exe (run tools\publish.ps1 first). The icon comes from the exe itself.
$ErrorActionPreference = 'Stop'
$exe = Join-Path $PSScriptRoot '..\AntColony\dist\AntColony.exe'
if (-not (Test-Path $exe)) { throw "Not published yet: $exe (run tools\publish.ps1 first)" }
$exe = (Resolve-Path $exe).Path

$desktop = [Environment]::GetFolderPath('Desktop')
$lnkPath = Join-Path $desktop 'Ant Colony.lnk'
$shell = New-Object -ComObject WScript.Shell
$lnk = $shell.CreateShortcut($lnkPath)
$lnk.TargetPath = $exe
$lnk.Arguments = ''
$lnk.IconLocation = "$exe,0"
$lnk.WorkingDirectory = Split-Path $exe
$lnk.Description = 'Ant Colony - a living ant farm simulation'
$lnk.Save()
Write-Host "Shortcut created: $lnkPath -> $exe"
