# Optional: builds Release, which publishes the runnable game (exe + DLLs) to AntColony\dist\
# (the same as a Release build in Visual Studio). -NoBuild only copies an existing Release build.
#   .\tools\command-line\publish.ps1
#   .\tools\command-line\publish.ps1 -NoBuild
param([switch]$NoBuild)
$ErrorActionPreference = 'Stop'

if (-not $NoBuild) {
    & (Join-Path $PSScriptRoot 'build.ps1') -Config Release
    exit $LASTEXITCODE
}
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..\AntColony')
$bin = Join-Path $root 'bin\x64\Release'
$dist = Join-Path $root 'dist'
if (-not (Test-Path (Join-Path $bin 'AntColony.exe'))) { throw "No Release build in $bin" }

New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item (Join-Path $bin 'AntColony.exe') $dist
Get-ChildItem $bin -Filter *.dll | Copy-Item -Destination $dist
Write-Host "Published to $dist" -ForegroundColor Green
Get-ChildItem $dist | Format-Table Name, Length -AutoSize
