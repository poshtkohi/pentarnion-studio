<#
.SYNOPSIS
    Stage Studio's optional OpenCASCADE SDK and standalone Gmsh under third-party.
.DESCRIPTION
    Requires Windows tar.exe with zstd support and curl.exe for uncached downloads.
    Run after the normal Windows dependencies have been prepared for the compiler
    and TBB runtimes. Existing installations are checked and never overwritten.
    Use -Offline with both pinned archives in <ThirdPartyRoot>\downloads.
#>
[CmdletBinding()]
param(
    [string]$ThirdPartyRoot,
    [switch]$Offline
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Assert-CadHash([string]$File, [string]$Sha256) {
    if (-not (Test-Path -LiteralPath $File -PathType Leaf)) {
        throw "Missing required CAD file: $File"
    }
    if ((Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash -ine $Sha256) {
        throw "CAD dependency SHA256 mismatch: $File"
    }
}

function Assert-CadPayload([string]$Folder, $Package) {
    foreach ($entry in $Package.installed_sha256.PSObject.Properties) {
        Assert-CadHash (Join-Path $Folder $entry.Name) $entry.Value
    }
}

$manifest = Join-Path (Split-Path -Parent $PSScriptRoot) 'third-party\cad.lock.json'
if ([string]::IsNullOrWhiteSpace($ThirdPartyRoot)) {
    $ThirdPartyRoot = Join-Path (Split-Path -Parent $PSScriptRoot) 'third-party'
}
$lock = Get-Content -LiteralPath $manifest -Raw | ConvertFrom-Json
if ($lock.schema_version -ne 1) { throw "Unsupported dependency lock: $manifest" }
$root = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($ThirdPartyRoot)
[IO.Directory]::CreateDirectory($root) | Out-Null
$root = (Get-Item -LiteralPath $root).FullName
$cache = Join-Path $root 'downloads'

foreach ($package in $lock.packages) {
    if ($package.directory -notin @('occt-sdk','gmsh')) { throw 'Unexpected CAD package directory.' }
    $target = Join-Path $root $package.directory
    $name = "$($package.name) $($package.version)"
    if (Test-Path -LiteralPath $target) {
        Assert-CadPayload $target $package
        Write-Host "Verified existing $name in $target"
        continue
    }

    $source = [Uri]$package.url
    $filename = [IO.Path]::GetFileName($source.AbsolutePath)
    if ($source.Scheme -ne 'https' -or -not $filename) { throw "Invalid CAD package URL: $source" }
    $archive = Join-Path $cache $filename
    if (-not (Test-Path -LiteralPath $archive -PathType Leaf)) {
        if ($Offline) { throw "Missing offline CAD archive: $archive" }
        [IO.Directory]::CreateDirectory($cache) | Out-Null
        $partial = Join-Path $cache ([Guid]::NewGuid().ToString('N') + '.partial')
        Write-Host "Downloading $name"
        try {
            & "$env:SystemRoot\System32\curl.exe" --proto '=https' --proto-redir '=https' -fsSL --retry 3 --connect-timeout 30 $source.AbsoluteUri -o $partial
            if ($LASTEXITCODE -ne 0) { throw "Could not download $name" }
            Assert-CadHash $partial $package.sha256
            [IO.File]::Move($partial, $archive)
        } finally {
            if (Test-Path -LiteralPath $partial -PathType Leaf) { Remove-Item -LiteralPath $partial }
        }
    }
    Assert-CadHash $archive $package.sha256

    # Extract in a private sibling so a failed extraction can never appear as
    # an installation. Directory.Move refuses to replace a concurrent install.
    $stage = Join-Path $root ('.cad-stage-' + [Guid]::NewGuid().ToString('N'))
    [IO.Directory]::CreateDirectory($stage) | Out-Null
    try {
        & "$env:SystemRoot\System32\tar.exe" -xf $archive -C $stage
        if ($LASTEXITCODE -ne 0) { throw "CAD extraction failed. Check Windows tar.exe support for the archive." }
        Assert-CadPayload $stage $package
        $stage = (Get-Item -LiteralPath $stage).FullName
        $target = [IO.Path]::GetFullPath($target)
        if ([IO.Path]::GetDirectoryName($stage) -ne $root -or [IO.Path]::GetDirectoryName($target) -ne $root) {
            throw 'Expected the CAD extraction and destination folders to be direct children of ThirdPartyRoot.'
        }
        [IO.Directory]::Move($stage, $target)
    } catch {
        throw "Staging $name failed in $stage. $($_.Exception.Message)"
    }
    Write-Host "Staged and verified $name in $target"
}
