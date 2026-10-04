# Builds and runs AntTests.exe. Extra arguments select test groups (e.g. "core golden").
#   .\tools\test.ps1
#   .\tools\test.ps1 -Config Release golden
param(
    [ValidateSet('Debug', 'Release')][string]$Config = 'Debug',
    [switch]$NoBuild,
    [Parameter(ValueFromRemainingArguments = $true)][string[]]$Groups
)
$ErrorActionPreference = 'Stop'

if (-not $NoBuild) {
    & (Join-Path $PSScriptRoot 'build.ps1') -Config $Config
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
$exe = Join-Path $PSScriptRoot "..\AntColony\bin\x64\$Config\AntTests.exe"
if (-not (Test-Path $exe)) { throw "AntTests.exe not found: $exe" }
& $exe @Groups
exit $LASTEXITCODE
