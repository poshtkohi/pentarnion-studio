param([Parameter(Mandatory=$true)][string]$Executable,
      [Parameter(Mandatory=$true)][string]$RunDirectory,
      [int]$Rows = 10000)

$ErrorActionPreference = 'Stop'
if ($Rows -lt 128 -or $Rows -gt 10000) { throw 'Use an example size from 128 through 10000.' }
$RunDirectory = [IO.Path]::GetFullPath($RunDirectory)
if (Test-Path -LiteralPath $RunDirectory) { throw 'Use a fresh run directory.' }
New-Item -ItemType Directory -Path $RunDirectory | Out-Null
$example = $PSScriptRoot
if (!(Test-Path -LiteralPath (Join-Path $example 'coefficient-model.p'))) {
    $example = Join-Path $PSScriptRoot 'example'
}
Copy-Item -LiteralPath (Join-Path $example 'coefficient-model.p') -Destination $RunDirectory
$template = Get-Content -LiteralPath (Join-Path $example 'live-resumable-search.p') -Raw
$template = $template.Replace('integer rows_to_search=10000;', "integer rows_to_search=$Rows;")
$program = Join-Path $RunDirectory 'live-resumable-search.p'
$out = Join-Path $RunDirectory 'interrupted.stdout.txt'
$err = Join-Path $RunDirectory 'interrupted.stderr.txt'
$segments = Join-Path $RunDirectory 'live-coefficients.json.rows'
$utf8 = [Text.UTF8Encoding]::new($false)
[IO.File]::WriteAllText($program,$template,$utf8)
$env:PENTA_TASK_WORKERS = '2'
$commandLine = '"' + $program + '"'
$process = Start-Process -FilePath $Executable -WorkingDirectory $RunDirectory -ArgumentList $commandLine `
    -WindowStyle Hidden -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
$watch = [Diagnostics.Stopwatch]::StartNew()
try {
    while (!(Test-Path -LiteralPath (Join-Path $segments '3.json'))) {
        if ($process.HasExited) {
            Get-Content -LiteralPath $out,$err
            throw 'The initial run exited before three atomic commits.'
        }
        if ($watch.Elapsed.TotalSeconds -gt 60) { throw 'The initial run did not reach its third commit.' }
        Start-Sleep -Milliseconds 25
    }
} finally {
    if (!$process.HasExited) { $process.Kill(); $process.WaitForExit() }
}

function Check-Rows {
    $items = [Collections.Generic.HashSet[int]]::new()
    foreach ($file in Get-ChildItem -LiteralPath $segments -Filter '*.json' -File) {
        $segment = Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json
        foreach ($entry in $segment.rows) {
            if ($entry.row -lt 1 -or $entry.row -gt $Rows -or !$items.Add($entry.row)) {
                throw "Invalid or duplicate committed ID $($entry.row) in $($file.Name)."
            }
        }
    }
    return $items.Count
}

$prior = Check-Rows
if ($prior -lt 96 -or $prior -ge $Rows) { throw "The interrupted commit count is outside the expected range: $prior." }
"Interrupted after $prior committed rows"
$env:PENTA_TASK_WORKERS = '4'
[IO.File]::WriteAllText($program,$template.Replace('integer workers=2;', 'integer workers=4;'),$utf8)
$lines = & $Executable $program
$lines | Tee-Object -FilePath (Join-Path $RunDirectory 'resume.stdout.txt')
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$new = $Rows - $prior
if (!($lines -match "^New rows, BDF steps, RHS evaluations and seconds $new ")) {
    throw "The restarted consumer did not receive exactly $new uncommitted rows."
}
if ((Check-Rows) -ne $Rows) { throw 'The resumed checkpoint does not cover every original row.' }
"Verified $Rows unique committed rows after restart with a different worker request"

$reference = Join-Path $RunDirectory 'mixed-serial-reference.p'
Copy-Item -LiteralPath (Join-Path $example 'mixed-serial-reference.p') -Destination $reference
& $Executable $reference
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& (Join-Path $PSScriptRoot 'verify-streamed-coefficients.ps1') -RunDirectory $RunDirectory -ExpectedRows $Rows
