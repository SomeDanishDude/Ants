# Optional: builds AntColony.sln from the command line (Visual Studio does the same with Build).
# MSBuild comes from the installed Visual Studio (found via vswhere). A Release build also publishes
# the game to AntColony\dist (see AntColony.vcxproj).
#   .\tools\command-line\build.ps1                    Debug
#   .\tools\command-line\build.ps1 -Config Release
#   .\tools\command-line\build.ps1 -Config All -Rebuild
param(
    [ValidateSet('Debug', 'Release', 'All')][string]$Config = 'Debug',
    [switch]$Rebuild
)
$ErrorActionPreference = 'Stop'

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'vswhere.exe not found - is Visual Studio installed?' }
$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\amd64\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild not found (needs the "Desktop development with C++" workload).' }

$sln = Resolve-Path (Join-Path $PSScriptRoot '..\..\AntColony\AntColony.sln')
$configs = if ($Config -eq 'All') { 'Debug', 'Release' } else { , $Config }
$target = if ($Rebuild) { 'Rebuild' } else { 'Build' }

foreach ($c in $configs) {
    Write-Host "== $target $c x64" -ForegroundColor Cyan
    & $msbuild $sln /m /nologo /v:minimal "/t:$target" "/p:Configuration=$c" /p:Platform=x64
    if ($LASTEXITCODE -ne 0) { Write-Host "Build failed ($c)" -ForegroundColor Red; exit $LASTEXITCODE }
}
Write-Host 'Build OK' -ForegroundColor Green
