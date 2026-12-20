[CmdletBinding()]
param([ValidateSet('Debug','Release')][string]$Configuration='Release',
      [ValidateSet('Build','Clean','Rebuild','Check')][string]$Action='Build',
      [switch]$Test,[switch]$Headless,[switch]$Run,
      [string]$MsysRoot = $(if($env:PENTA_MSYS2_ROOT){$env:PENTA_MSYS2_ROOT}else{'C:\msys64'}))
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$sdk = Join-Path $root 'third-party\windows-deps\ucrt64'
$cmake = Join-Path $sdk 'bin\cmake.exe'
$ctest = Join-Path $sdk 'bin\ctest.exe'
$compiler = Join-Path $MsysRoot 'ucrt64\bin\g++.exe'
if (!(Test-Path -LiteralPath $cmake)) { throw 'Run tools\bootstrap-windows.ps1 first.' }
if (!(Test-Path -LiteralPath $compiler)) { throw 'Set PENTA_MSYS2_ROOT to the existing MSYS2 root.' }
$oldPath = $env:PATH
$env:PATH = "$sdk\bin;$MsysRoot\ucrt64\bin;$oldPath"
$preset = 'windows-' + $Configuration.ToLowerInvariant()
if ($Headless) { $preset = 'windows-headless' }
Push-Location $root
try {
    & $cmake --preset $preset "-DCMAKE_CXX_COMPILER=$compiler"
    if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed.' }
    if ($Action -eq 'Clean' -or $Action -eq 'Rebuild') {
        & $cmake --build --preset $preset --target clean
        if ($LASTEXITCODE -ne 0) { throw 'CMake clean failed.' }
        if ($Action -eq 'Clean') { exit 0 }
    }
    & $cmake --build --preset $preset --parallel 4
    if ($LASTEXITCODE -ne 0) { throw 'CMake build failed.' }
    if ($Test -or $Action -eq 'Check') {
        & $ctest --preset $preset
        if ($LASTEXITCODE -ne 0) { throw 'CTest failed.' }
    }
    if ($Run -and !$Headless) {
        Start-Process -FilePath (Join-Path $root "build\$preset\bin\pentarnion-studio.exe") -WorkingDirectory $root
    }
} finally { Pop-Location; $env:PATH = $oldPath }
