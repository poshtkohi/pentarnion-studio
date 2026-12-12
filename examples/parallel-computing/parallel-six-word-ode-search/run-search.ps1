#requires -Version 5.1
[CmdletBinding()]
param(
    [string]$PentaRun = (Join-Path $PSScriptRoot '../../../build/windows-release/bin/penta-run.exe')
)
$ErrorActionPreference = 'Stop'
$program = Get-Item -LiteralPath $PentaRun
if ($program.PSIsContainer) { throw 'Specify the penta-run executable.' }
& $program.FullName (Join-Path $PSScriptRoot 'search.p')
if ($LASTEXITCODE -ne 0) { throw "Search failed with exit code $LASTEXITCODE." }
