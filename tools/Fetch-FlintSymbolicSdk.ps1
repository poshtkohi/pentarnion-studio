# Fetch the pinned FLINT SDK in an isolated directory for an optional UCRT64 build.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string] $OutputDirectory
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$destination = [IO.Path]::GetFullPath($OutputDirectory)
New-Item -Path $destination -ItemType Directory -Force | Out-Null
$archiveName = 'mingw-w64-ucrt-x86_64-flint-3.6.0-3-any.pkg.tar.zst'
$archivePath = Join-Path $destination $archiveName
$expectedSha256 = 'f0d9ee145432bf393db5a3b20d93df0bfd97be123d50e1db653c9183ac0e59af'
$officialPackage = 'https://mirror.msys2.org/mingw/ucrt64/' + $archiveName

if (-not (Test-Path -LiteralPath $archivePath -PathType Leaf)) {
    $temporaryPath = Join-Path $destination ('.flint-download-' + [Guid]::NewGuid().ToString('N'))
    try {
        & curl.exe --fail --show-error --silent --location --connect-timeout 20 --max-time 180 $officialPackage --output $temporaryPath
        if ($LASTEXITCODE -ne 0) { throw "FLINT download failed with code $LASTEXITCODE." }
        if ((Get-FileHash -LiteralPath $temporaryPath -Algorithm SHA256).Hash -ne $expectedSha256) {
            throw 'The official archive failed its pinned SHA-256 check.'
        }
        Move-Item -LiteralPath $temporaryPath -Destination $archivePath
    } finally {
        if (Test-Path -LiteralPath $temporaryPath -PathType Leaf) {
            Remove-Item -LiteralPath $temporaryPath
        }
    }
}

if ((Get-FileHash -LiteralPath $archivePath -Algorithm SHA256).Hash -ne $expectedSha256) {
    throw 'The existing FLINT archive failed its pinned SHA-256 check.'
}
& tar.exe -xf $archivePath -C $destination ucrt64
if ($LASTEXITCODE -ne 0) { throw "FLINT archive extraction failed with code $LASTEXITCODE." }

$flintRoot = Join-Path $destination 'ucrt64'
foreach ($relativeFile in @('include/flint/flint.h', 'lib/libflint.dll.a', 'bin/libflint-24.dll', 'share/licenses/flint/COPYING.LESSER')) {
    if (-not (Test-Path -LiteralPath (Join-Path $flintRoot $relativeFile) -PathType Leaf)) {
        throw "The pinned archive lacks $relativeFile."
    }
}

Write-Output $flintRoot
