# Optional: builds and runs AntTests.exe from the command line (in Visual Studio: set AntTests as the
# startup project and press Ctrl+F5). Extra arguments select test groups (e.g. "core golden").
#   .\tools\command-line\test.ps1
#   .\tools\command-line\test.ps1 -Config Release golden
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
$exe = Join-Path $PSScriptRoot "..\..\AntColony\bin\x64\$Config\AntTests.exe"
if (-not (Test-Path $exe)) { throw "AntTests.exe not found: $exe" }
& $exe @Groups
exit $LASTEXITCODE
