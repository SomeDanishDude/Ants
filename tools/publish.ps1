# Builds Release and copies the runnable game (exe + DLLs) to AntColony\dist\.
#   .\tools\publish.ps1
#   .\tools\publish.ps1 -NoBuild
param([switch]$NoBuild)
$ErrorActionPreference = 'Stop'

if (-not $NoBuild) {
    & (Join-Path $PSScriptRoot 'build.ps1') -Config Release
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
$root = Resolve-Path (Join-Path $PSScriptRoot '..\AntColony')
$bin = Join-Path $root 'bin\x64\Release'
$dist = Join-Path $root 'dist'
if (-not (Test-Path (Join-Path $bin 'AntColony.exe'))) { throw "No Release build in $bin" }

New-Item -ItemType Directory -Force $dist | Out-Null
Get-ChildItem $dist -File | Remove-Item -Force
Copy-Item (Join-Path $bin 'AntColony.exe') $dist
Get-ChildItem $bin -Filter *.dll | Copy-Item -Destination $dist
Write-Host "Published to $dist" -ForegroundColor Green
Get-ChildItem $dist | Format-Table Name, Length -AutoSize
