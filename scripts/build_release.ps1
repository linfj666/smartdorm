param(
    [string]$QtRoot = 'D:\soft\Qt\6.11.2\mingw_64',
    [string]$MingwBin = 'D:\soft\Qt\Tools\mingw1310_64\bin',
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$qmake = Join-Path $QtRoot 'bin\qmake.exe'
$windeployqt = Join-Path $QtRoot 'bin\windeployqt.exe'
$make = Join-Path $MingwBin 'mingw32-make.exe'

foreach ($tool in @($qmake, $windeployqt, $make)) {
    if (-not (Test-Path -LiteralPath $tool)) {
        throw "Required tool not found: $tool"
    }
}

$running = @(Get-Process -Name 'smartdorm', 'device_simulator' -ErrorAction SilentlyContinue)
if ($running.Count -gt 0) {
    throw 'Close running smartdorm.exe / device_simulator.exe before rebuilding (the executables are locked).'
}

$env:Path = "$QtRoot\bin;$MingwBin;" + $env:Path
$dist = Join-Path $ProjectRoot 'dist\SmartDorm_Release'
$distFull = [System.IO.Path]::GetFullPath($dist)
$rootFull = [System.IO.Path]::GetFullPath($ProjectRoot)
if (-not $distFull.StartsWith($rootFull, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Refusing to use dist path outside the project: $distFull"
}

function Build-QmakeProject {
    param([string]$Directory, [string]$ProjectFile)
    New-Item -ItemType Directory -Force -Path $Directory | Out-Null
    Push-Location -LiteralPath $Directory
    try {
        & $qmake $ProjectFile 'CONFIG+=release CONFIG-=debug' | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "qmake failed for $ProjectFile" }
        & $make '-j8' | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "mingw32-make failed for $ProjectFile" }
    } finally {
        Pop-Location
    }
}

Build-QmakeProject -Directory (Join-Path $ProjectRoot 'build_simulator_release') `
    -ProjectFile (Join-Path $ProjectRoot 'simulator\device_simulator.pro')
Build-QmakeProject -Directory (Join-Path $ProjectRoot 'build_release') `
    -ProjectFile (Join-Path $ProjectRoot 'smartdorm.pro')

if ($Clean -and (Test-Path -LiteralPath $dist)) {
    Remove-Item -LiteralPath $dist -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $dist | Out-Null
Copy-Item -LiteralPath (Join-Path $ProjectRoot 'build_simulator_release\release\device_simulator.exe') -Destination $dist -Force
Copy-Item -LiteralPath (Join-Path $ProjectRoot 'build_release\release\smartdorm.exe') -Destination $dist -Force
Copy-Item -LiteralPath (Join-Path $ProjectRoot 'README.md') -Destination $dist -Force
$distDocs = Join-Path $dist 'docs'
if (Test-Path -LiteralPath $distDocs) { Remove-Item -LiteralPath $distDocs -Recurse -Force }
Copy-Item -LiteralPath (Join-Path $ProjectRoot 'docs') -Destination $distDocs -Recurse -Force

foreach ($exe in @('smartdorm.exe', 'device_simulator.exe')) {
    & $windeployqt '--release' '--no-translations' '--compiler-runtime' '--dir' $dist (Join-Path $dist $exe) | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed for $exe" }
}

[pscustomobject]@{
    Dist = $dist
    MainExe = Join-Path $dist 'smartdorm.exe'
    SimulatorExe = Join-Path $dist 'device_simulator.exe'
    TotalMB = [math]::Round((Get-ChildItem -LiteralPath $dist -Recurse | Measure-Object Length -Sum).Sum / 1MB, 2)
}
