# Creates an "Ant Colony" shortcut on the Desktop that opens the (frozen) web prototype in an Edge app window.
# Replaced at the end of the C++ port by a shortcut to AntColony.exe.
$game = (Resolve-Path (Join-Path $PSScriptRoot '..\web-prototype\index.html')).Path
$icon = (Resolve-Path (Join-Path $PSScriptRoot '..\web-prototype\icon.ico')).Path
$edge = @("${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe", "$env:ProgramFiles\Microsoft\Edge\Application\msedge.exe") |
  Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $edge) { throw 'Microsoft Edge was not found.' }

$url = ([System.Uri]$game).AbsoluteUri
$args = "--app=`"$url`" --start-maximized"

$desktop = [Environment]::GetFolderPath('Desktop')
$lnkPath = Join-Path $desktop 'Ant Colony.lnk'
$shell = New-Object -ComObject WScript.Shell
$lnk = $shell.CreateShortcut($lnkPath)
$lnk.TargetPath = $edge
$lnk.Arguments = $args
$lnk.IconLocation = "$icon,0"
$lnk.WorkingDirectory = Split-Path $game
$lnk.Description = 'Ant Colony - a living ant farm simulation'
$lnk.Save()
Write-Host "Shortcut created: $lnkPath"
