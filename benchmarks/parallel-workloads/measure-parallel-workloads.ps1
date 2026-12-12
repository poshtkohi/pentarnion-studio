param(
    [Parameter(Mandatory=$true)][string] $Runner,
    [ValidateRange(3,20)][int] $Trials = 5,
    [string] $OutputFile = 'parallel-workloads-trials.json',
    [string] $Compiler = 'Not supplied',
    [string] $CompilerFlags = 'Not supplied'
)

$ErrorActionPreference = 'Stop'
$runnerPath = (Resolve-Path -LiteralPath $Runner).Path
$runnerHash = (Get-FileHash -LiteralPath $runnerPath).Hash
$workerDeclaration = 'integer benchmark_workers=0;'
$scheduleDeclaration = 'string benchmark_schedule="guided";'
$workloads = @(
    @{id='B2'; source='uniform-and-tiny-work.p'; cases=[ordered]@{uniform=96; tiny=1024}; policies=@('static'); grain=8},
    @{id='B3'; source='nested-irregular-work.p'; cases=[ordered]@{nested=12}; policies=@('dynamic','guided'); grain=1},
    @{id='B4'; source='read-only-capture-and-disjoint-writes.p'; cases=[ordered]@{disjoint=128}; policies=@('static'); grain=8}
)

function Invoke-Workload([string] $InputPath, $Expected) {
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
        $clock = [Diagnostics.Stopwatch]::StartNew()
        while (!$process.WaitForExit(10)) {
            $process.Refresh()
            $peak = [Math]::Max($peak, $process.PeakWorkingSet64)
            if ($clock.Elapsed.TotalSeconds -gt 30) {
                $process.Kill()
                throw 'A benchmark run exceeded the 30 second liveness limit.'
            }
        }
        if ($process.ExitCode -ne 0) { throw $stderr.GetAwaiter().GetResult() }
        $lines = $stdout.GetAwaiter().GetResult() -split '\r?\n'
        $resultLines = @($lines | Where-Object { $_ -match '^RESULT ' })
        $activity = @($lines | Where-Object { $_ -match '^ACTIVITY [0-9]+ [0-9]+$' })
        $timeLines = @($lines | Where-Object { $_ -match '^TIME ' })
        if ($activity.Count -ne 1 -or $timeLines.Count -ne $Expected.Count) { throw 'Missing timing or activity measurements.' }
        $counts = $activity[0].Split(' ')
        $timings = [ordered]@{}
        foreach ($label in $Expected.Keys) {
            $times = @($timeLines | Where-Object { $_.StartsWith("TIME $label ") })
            $identifiers = @($resultLines | Where-Object { $_.StartsWith("RESULT $label ") })
            if ($times.Count -ne 1 -or $identifiers.Count -ne $Expected[$label]) {
                throw "Expected a timing and every numerical result for $label."
            }
            for ($index=0; $index -lt $identifiers.Count; $index++) {
                if (!$identifiers[$index].StartsWith("RESULT $label $($index+1) ")) {
                    throw "The result indices for $label are incomplete or out of order."
                }
            }
            $timings[$label] = [double]::Parse($times[0].Substring($label.Length + 6), [Globalization.CultureInfo]::InvariantCulture)
        }
        $resultBytes = [Text.Encoding]::UTF8.GetBytes($resultLines -join "`n")
        return [ordered]@{
            elapsed_seconds = $timings
            peak_working_set_bytes = $peak
            scheduler_capacity = [int] $counts[1]
            scheduler_peak = [int] $counts[2]
            result_sha256 = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($resultBytes))
        }
    } finally { $process.Dispose() }
}

$scratch = Join-Path ([IO.Path]::GetTempPath()) ('pentarnion-parallel-bench-' + [Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($scratch) | Out-Null
$inputPath = Join-Path $scratch 'workload.p'
$measurements = [Collections.Generic.List[object]]::new()
try {
    foreach ($workload in $workloads) {
        $source = [IO.File]::ReadAllText((Join-Path $PSScriptRoot $workload.source))
        if ($source.Split($workerDeclaration).Count -ne 2) { throw 'Expected one benchmark worker declaration.' }
        if ($workload.policies.Count -gt 1 -and $source.Split($scheduleDeclaration).Count -ne 2) {
            throw 'Expected one benchmark schedule declaration.'
        }
        $reference = $null
        $settings = @(@{workers=0; schedule='serial'})
        foreach ($schedule in $workload.policies) {
            foreach ($workers in 1,2,4) { $settings += @{workers=$workers; schedule=$schedule} }
        }
        for ($trial=1; $trial -le $Trials; $trial++) {
            foreach ($setting in $settings) {
                $variant = $source.Replace($workerDeclaration, "integer benchmark_workers=$($setting.workers);")
                if ($workload.policies.Count -gt 1 -and $setting.workers -gt 0) {
                    $variant = $variant.Replace($scheduleDeclaration, ('string benchmark_schedule="{0}";' -f $setting.schedule))
                }
                [IO.File]::WriteAllText($inputPath, $variant)
                $record = Invoke-Workload $inputPath $workload.cases
                if ($null -eq $reference) { $reference = $record.result_sha256 }
                if ($record.result_sha256 -cne $reference) {
                    throw "The $($workload.id) results differed for trial $trial with $($setting.workers) workers and $($setting.schedule) scheduling."
                }
                $record.workload = $workload.id
                $record.trial = $trial
                $record.workers = $setting.workers
                $record.schedule = $setting.schedule
                $record.grain = if ($setting.workers -gt 0) { $workload.grain } else { 0 }
                $measurements.Add([pscustomobject] $record)
            }
        }
    }
} finally {
    if ([IO.File]::Exists($inputPath)) { [IO.File]::Delete($inputPath) }
    [IO.Directory]::Delete($scratch)
}
if ((Get-FileHash -LiteralPath $runnerPath).Hash -cne $runnerHash) { throw 'The tested binary changed during the benchmark.' }

$summary = foreach ($group in ($measurements | Group-Object workload,schedule,workers)) {
    $subset = $group.Group
    foreach ($label in $subset[0].elapsed_seconds.Keys) {
        $sorted = @($subset | ForEach-Object { $_.elapsed_seconds[$label] } | Sort-Object)
        $median = if ($sorted.Count % 2) { $sorted[($sorted.Count - 1) / 2] } else {
            ($sorted[$sorted.Count / 2 - 1] + $sorted[$sorted.Count / 2]) / 2
        }
        [pscustomobject][ordered]@{
            workload=$subset[0].workload; phase=$label; schedule=$subset[0].schedule; workers=$subset[0].workers
            median_seconds=$median; minimum_seconds=$sorted[0]; maximum_seconds=$sorted[-1]
            peak_working_set_bytes=($subset | Measure-Object peak_working_set_bytes -Maximum).Maximum
            peak_compute_tasks=($subset | Measure-Object scheduler_peak -Maximum).Maximum
        }
    }
}
$cpuName = [Microsoft.Win32.Registry]::GetValue('HKEY_LOCAL_MACHINE\HARDWARE\DESCRIPTION\System\CentralProcessor\0', 'ProcessorNameString', 'Unavailable')
$report = [ordered]@{
    result_validation='All indexed results match the serial reference at Studio display precision.'
    compiler=$Compiler; compiler_flags=$CompilerFlags; runner_sha256=$runnerHash
    os=[Runtime.InteropServices.RuntimeInformation]::OSDescription
    cpu=$cpuName.Trim(); reported_logical_processors=[Environment]::ProcessorCount
    timing='Internal wall time after source parsing, a warm-up call and data initialization. No native numerical libraries form part of these workloads.'
    memory='Whole-process peak working set sampled every 10 ms.'
    summary=@($summary); trials=@($measurements)
}
$report | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath $OutputFile -Encoding UTF8
$summary | Format-Table -AutoSize
