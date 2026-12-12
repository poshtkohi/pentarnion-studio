param(
    [Parameter(Mandatory=$true)][string] $Runner,
    [ValidateRange(3,20)][int] $Trials = 5,
    [string] $OutputFile = 'native-and-pipeline-trials.json'
)

$ErrorActionPreference = 'Stop'
$runnerPath = (Resolve-Path -LiteralPath $Runner).Path
$runnerHash = (Get-FileHash -LiteralPath $runnerPath).Hash
$workerDeclaration = 'integer benchmark_workers=0;'
$modes = @(0,1,2,4)
$workloads = @(
    @{id='B5'; source='ode-ensemble.p'; lines=24; tolerance=0.0; warm='Both BDF models already evaluated once per invocation.'},
    @{id='B6'; source='fitting-and-linalg.p'; lines=12; tolerance=5e-10; warm='One fit and matrix multiplication precede timing.'},
    @{id='B8'; source='bounded-pipeline.p'; lines=1; tolerance=0.0; warm='One simulator recurrence precedes timing. No native compilation.'}
)

function Invoke-Workload([string] $SourcePath, [int] $Budget, [int] $ResultLines) {
    $start = [Diagnostics.ProcessStartInfo]::new($runnerPath)
    $start.ArgumentList.Add($SourcePath)
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.Environment['PENTA_TASK_WORKERS'] = [string]$Budget
    $start.Environment['OPENBLAS_NUM_THREADS'] = '1'
    $start.Environment['OMP_NUM_THREADS'] = '1'
    $elapsedProcess = [Diagnostics.Stopwatch]::StartNew()
    $process = [Diagnostics.Process]::Start($start)
    try {
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        $peak = 0L
        while (!$process.WaitForExit(10)) {
            $process.Refresh()
            try { $peak = [Math]::Max($peak, $process.PeakWorkingSet64) }
            catch [InvalidOperationException] { if (!$process.HasExited) { throw } }
            if ($elapsedProcess.Elapsed.TotalSeconds -gt 90) {
                $process.Kill($true)
                throw "The benchmark exceeded 90 seconds for $SourcePath."
            }
        }
        $elapsedProcess.Stop()
        if ($process.ExitCode -ne 0) { throw $stderr.GetAwaiter().GetResult() }
        $lines = $stdout.GetAwaiter().GetResult() -split '\r?\n'
        $elapsed = @($lines | Where-Object { $_ -match '^MEASURE ' })
        $activity = @($lines | Where-Object { $_ -match '^ACTIVITY ' })
        $results = @($lines | Where-Object { $_ -match '^RESULT ' })
        if ($elapsed.Count -ne 1 -or $activity.Count -ne 1 -or $results.Count -ne $ResultLines) {
            throw "Unexpected benchmark output for $SourcePath."
        }
        $counts = $activity[0].Split(' ')
        return [ordered]@{
            elapsed_seconds = [double]::Parse($elapsed[0].Substring(8), [Globalization.CultureInfo]::InvariantCulture)
            process_elapsed_seconds = $elapsedProcess.Elapsed.TotalSeconds
            peak_working_set_bytes = $peak
            scheduler_capacity = [int]$counts[1]
            scheduler_peak = [int]$counts[2]
            results = $results
        }
    } finally { $process.Dispose() }
}

function Get-Summary([double[]] $Values) {
    $sample = @($Values | Sort-Object)
    $median = if ($sample.Count % 2) { $sample[($sample.Count - 1) / 2] } else {
        ($sample[$sample.Count / 2 - 1] + $sample[$sample.Count / 2]) / 2
    }
    return [ordered]@{median=$median; min=$sample[0]; max=$sample[-1]}
}

function Test-EquivalentResult([string[]] $Reference, [string[]] $Current, [double] $Tolerance) {
    $culture = [Globalization.CultureInfo]::InvariantCulture
    for ($row=0; $row -lt $Reference.Count; ++$row) {
        if ($Reference[$row] -ceq $Current[$row]) { continue }
        if ($Tolerance -eq 0) { return $false }
        $left = $Reference[$row] -split '\s+'
        $right = $Current[$row] -split '\s+'
        if ($left.Count -ne $right.Count -or $left[1] -cne $right[1]) { return $false }
        for ($column=2; $column -lt $left.Count; ++$column) {
            $expected = [double]::Parse($left[$column], $culture)
            $observed = [double]::Parse($right[$column], $culture)
            if (![double]::IsFinite($observed) -or [Math]::Abs($expected-$observed) -gt $Tolerance*(1+[Math]::Abs($expected))) { return $false }
        }
    }
    return $true
}

$scratchParent = (Resolve-Path -LiteralPath $PSScriptRoot).Path
$scratch = Join-Path $scratchParent ('measure-run-' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $scratch | Out-Null
$records = [Collections.Generic.List[object]]::new()
try {
    foreach ($work in $workloads) {
        $source = [IO.File]::ReadAllText((Join-Path $PSScriptRoot $work.source))
        if ($source.Split($workerDeclaration).Count -ne 2) { throw "Expected one worker declaration in $($work.source)." }
        $paths = @{}
        foreach ($workers in $modes) {
            $directory = Join-Path $scratch ($work.id + '-' + $workers)
            New-Item -ItemType Directory -Path $directory | Out-Null
            $paths[$workers] = Join-Path $directory $work.source
            [IO.File]::WriteAllText($paths[$workers], $source.Replace($workerDeclaration, "integer benchmark_workers=$workers;"))
            if ($work.id -eq 'B5') { Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'ensemble-algebra.json') -Destination $directory }
        }
        $reference = $null
        for ($trial = 0; $trial -le $Trials; ++$trial) {
            foreach ($workers in $modes) {
                $item = Invoke-Workload $paths[$workers] ([Math]::Max(1,$workers)) $work.lines
                if ($null -eq $reference) { $reference = $item.results }
                if (!(Test-EquivalentResult $reference $item.results $work.tolerance)) {
                    throw "$($work.id) output differs for trial $trial, mode $workers."
                }
                $item.workload = $work.id
                $item.workers = $workers
                $item.trial = $trial
                $item.cache = if ($trial -eq 0) {'cold'} else {'warm'}
                $records.Add($item)
            }
        }
    }
} finally {
    $checked = Get-Item -LiteralPath $scratch -ErrorAction SilentlyContinue
    if ($checked -and $checked.Parent.FullName -eq $scratchParent -and $checked.Name.StartsWith('measure-run-')) {
        Remove-Item -LiteralPath $checked.FullName -Recurse -Force
    }
}

$currentHash = (Get-FileHash -LiteralPath $runnerPath).Hash
if ($currentHash -cne $runnerHash) { throw 'The command-line executable changed during measurement.' }
$runnerDirectory = Split-Path -Parent $runnerPath
$moduleDirectory = Join-Path $runnerDirectory 'modules'
$moduleHashes = [ordered]@{}
foreach ($name in 'penta_fit.dll','penta_linalg.dll','penta_blas.dll','libceres.dll','libopenblas.dll') {
    $candidate = Join-Path $moduleDirectory $name
    if (!(Test-Path -LiteralPath $candidate)) { $candidate = Join-Path $runnerDirectory $name }
    if (Test-Path -LiteralPath $candidate) { $moduleHashes[$name] = (Get-FileHash -LiteralPath $candidate).Hash }
}
$summary = foreach ($work in $workloads) {
    foreach ($workers in $modes) {
        $cold = $records | Where-Object {$_.workload -eq $work.id -and $_.workers -eq $workers -and $_.cache -eq 'cold'}
        $warm = @($records | Where-Object {$_.workload -eq $work.id -and $_.workers -eq $workers -and $_.cache -eq 'warm'})
        [ordered]@{
            workload=$work.id; workers=$workers; cold_process_seconds=$cold.process_elapsed_seconds
            warm_seconds=(Get-Summary @($warm.elapsed_seconds))
            warm_process_seconds=(Get-Summary @($warm.process_elapsed_seconds))
            peak_working_set_bytes=($warm.peak_working_set_bytes | Measure-Object -Maximum).Maximum
            scheduler_peak=($warm.scheduler_peak | Measure-Object -Maximum).Maximum
        }
    }
}
$report = [ordered]@{
    runner_sha256=$runnerHash
    runner_version=(& $runnerPath --version | Out-String).Trim()
    measured_at_utc=[DateTime]::UtcNow.ToString('o')
    module_sha256=$moduleHashes
    platform=[Runtime.InteropServices.RuntimeInformation]::OSDescription
    cpu=[Microsoft.Win32.Registry]::GetValue('HKEY_LOCAL_MACHINE\HARDWARE\DESCRIPTION\System\CentralProcessor\0','ProcessorNameString','Unavailable').Trim()
    reported_logical_processors=[Environment]::ProcessorCount
    worker_budget='Mode 0 is a serial reference with process budget 1. Modes 1, 2 and 4 are the task API and impose the same process-wide cap.'
    measurement='Each cold trial starts a distinct fresh cache. Every warm trial reuses that mode cache in a fresh runner process. Timed regions follow one warm-up solve or routine. Min and max show dispersion.'
    memory='Peak runner working set is sampled at 10 ms or faster. Child compiler working sets are excluded.'
    native_thread_environment=@{OPENBLAS_NUM_THREADS=1; OMP_NUM_THREADS=1}
    phases=$workloads
    validation='Output ordinals and row counts match. B5 and B8 match the printed serial reference exactly. B6 matches within 5e-10*(1+abs(reference)) for each reported scalar. Per-item scientific assertions also run inside the workloads.'
    summary=@($summary)
    trials=@($records)
}
$report | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath $OutputFile -Encoding UTF8
$summary | ForEach-Object {
    "{0} workers={1} warm median={2:F4}s [{3:F4},{4:F4}] cold process={5:F4}s peak={6} (scheduler)" -f
        $_.workload,$_.workers,$_.warm_seconds.median,$_.warm_seconds.min,$_.warm_seconds.max,$_.cold_process_seconds,$_.scheduler_peak
}
