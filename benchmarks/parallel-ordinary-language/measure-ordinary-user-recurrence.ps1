param(
    [Parameter(Mandatory=$true)][string] $Runner,
    [ValidateRange(3,20)][int] $Trials = 5,
    [string] $OutputFile = 'ordinary-user-recurrence-trials.json'
)

$ErrorActionPreference = 'Stop'
$runnerPath = (Resolve-Path -LiteralPath $Runner).Path
$source = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'ordinary-user-recurrence.p'))
$workerDeclaration = 'integer benchmark_workers=0;'
if ($source.Split($workerDeclaration).Count -ne 2) { throw 'Expected one benchmark worker declaration.' }

function Invoke-RecurrenceBenchmark([string] $InputPath) {
    $start = [Diagnostics.ProcessStartInfo]::new($runnerPath)
    $start.ArgumentList.Add($InputPath)
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $process = [Diagnostics.Process]::Start($start)
    try {
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        $peak = 0L
        while (!$process.WaitForExit(10)) {
            $process.Refresh()
            $peak = [Math]::Max($peak, $process.PeakWorkingSet64)
        }
        if ($process.ExitCode -ne 0) { throw $stderr.GetAwaiter().GetResult() }
        $lines = $stdout.GetAwaiter().GetResult() -split '\r?\n'
        $elapsed = @($lines | Where-Object { $_ -match '^B1TIME ' })
        $activity = @($lines | Where-Object { $_ -match '^B1ACTIVITY ' })
        $results = @($lines | Where-Object { $_ -match '^B1RESULT ' })
        if ($elapsed.Count -ne 1 -or $activity.Count -ne 1 -or $results.Count -ne 16) {
            throw 'Benchmark did not produce one measurement and all 16 results.'
        }
        $activeCounts = $activity[0].Split(' ')
        return [ordered]@{
            elapsed_seconds = [double]::Parse($elapsed[0].Substring(7), [Globalization.CultureInfo]::InvariantCulture)
            peak_working_set_bytes = $peak
            scheduler_capacity = [int] $activeCounts[1]
            scheduler_peak = [int] $activeCounts[2]
            results = $results
        }
    } finally { $process.Dispose() }
}

$scratch = Join-Path ([IO.Path]::GetTempPath()) ('pentarnion-ordinary-bench-' + [Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($scratch) | Out-Null
$inputPath = Join-Path $scratch 'recurrence.p'
$measurements = [Collections.Generic.List[object]]::new()
$reference = $null
try {
    for ($trial=1; $trial -le $Trials; $trial++) {
        foreach ($workers in 0,1,2,4) {
            [IO.File]::WriteAllText($inputPath, $source.Replace($workerDeclaration, "integer benchmark_workers=$workers;"))
            $record = Invoke-RecurrenceBenchmark $inputPath
            $resultVector = $record.results -join "`n"
            if ($null -eq $reference) { $reference = $resultVector }
            if ($resultVector -cne $reference) { throw "The results differed for trial $trial and workers $workers." }
            $record.trial = $trial
            $record.workers = $workers
            $measurements.Add($record)
        }
    }
} finally {
    if ([IO.File]::Exists($inputPath)) { [IO.File]::Delete($inputPath) }
    [IO.Directory]::Delete($scratch)
}

$groups = foreach ($workers in 0,1,2,4) {
    $sorted = @($measurements | Where-Object workers -EQ $workers | ForEach-Object elapsed_seconds | Sort-Object)
    $median = if ($sorted.Count % 2) { $sorted[($sorted.Count - 1) / 2] } else {
        ($sorted[$sorted.Count / 2 - 1] + $sorted[$sorted.Count / 2]) / 2
    }
    [ordered]@{workers=$workers; median_seconds=$median; minimum_seconds=$sorted[0]; maximum_seconds=$sorted[-1]}
}
$cpuName = [Microsoft.Win32.Registry]::GetValue('HKEY_LOCAL_MACHINE\HARDWARE\DESCRIPTION\System\CentralProcessor\0', 'ProcessorNameString', 'Unavailable')
$report = [ordered]@{
    workload = '16 independent ordinary-language recurrences of 400 steps'
    result_validation = 'All 16 values equal the serial reference at the displayed precision for every trial.'
    compiler = 'Windows UCRT64 Release build when run with the local release executable'
    runner_sha256 = (Get-FileHash -LiteralPath $runnerPath).Hash
    os = [Runtime.InteropServices.RuntimeInformation]::OSDescription
    cpu = $cpuName.Trim()
    reported_logical_processors = [Environment]::ProcessorCount
    scheduler = 'dynamic scheduling with grain 1'
    timing = 'The internal execution timer excludes process startup, a warm-up function call and output formatting.'
    memory = 'Peak working set is sampled at 10 ms intervals for the whole process.'
    summary = @($groups)
    trials = @($measurements)
}
$report | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $OutputFile -Encoding UTF8
$groups | ForEach-Object { [pscustomobject] $_ } | Format-Table -AutoSize
