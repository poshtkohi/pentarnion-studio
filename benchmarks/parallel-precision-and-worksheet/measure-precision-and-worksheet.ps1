param(
    [Parameter(Mandatory=$true)][string] $Runner,
    [ValidateRange(3,20)][int] $Trials=5,
    [string] $OutputFile='precision-and-worksheet-trials.json'
)

$ErrorActionPreference='Stop'
$exe=(Resolve-Path -LiteralPath $Runner).Path
$temporary=[IO.Path]::Combine([IO.Path]::GetTempPath(),'penta-task-measure-'+[Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($temporary) | Out-Null
$temporalFiles=[Collections.Generic.List[string]]::new()
$measurements=[Collections.Generic.List[object]]::new()

function Invoke-Sample([string] $path,[int] $workerCount,[string] $label) {
    $start=[Diagnostics.ProcessStartInfo]::new($exe)
    $start.ArgumentList.Add($path)
    $start.Environment['OMP_NUM_THREADS']='1'
    if($workerCount -gt 0){$start.Environment['PENTA_TASK_WORKERS']=[string]$workerCount}
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.RedirectStandardError=$true
    $watch=[Diagnostics.Stopwatch]::StartNew()
    $process=[Diagnostics.Process]::Start($start)
    try {
        $out=$process.StandardOutput.ReadToEndAsync()
        $errorText=$process.StandardError.ReadToEndAsync()
        $peak=0L
        while(!$process.WaitForExit(5)) {
            $process.Refresh()
            try {$peak=[Math]::Max($peak,$process.PeakWorkingSet64)} catch [InvalidOperationException] {}
        }
        $watch.Stop()
        if($process.ExitCode){throw $errorText.GetAwaiter().GetResult()}
        $lines=$out.GetAwaiter().GetResult() -split '\r?\n'
        $result=@($lines | Where-Object {$_ -match ('^'+$label+'RESULT ')})
        $timer=@($lines | Where-Object {$_ -match ('^'+$label+'TIME ')})
        $stopped=@($lines | Where-Object {$_ -match '^B9CANCEL '})
        if($result.Count -eq 0 -or $timer.Count -ne 1){throw 'Missing execution or result markers.'}
        [ordered]@{
            value=$result -join '|'
            seconds=[double]::Parse($timer[0].Split(' ')[1],[Globalization.CultureInfo]::InvariantCulture)
            process_seconds=$watch.Elapsed.TotalSeconds
            process_working_set_bytes=$peak
            cancellation_seconds=if($stopped.Count){[double]::Parse($stopped[0].Split(' ')[1],[Globalization.CultureInfo]::InvariantCulture)}else{$null}
        }
    } finally {$process.Dispose()}
}

try {
    foreach($file in 'precision-scalars.p','submission-and-cancellation.p','submission-and-cancellation.pw'){
        $path=Join-Path $temporary $file
        $temporalFiles.Add($path)
        $body=[IO.File]::ReadAllText((Join-Path $PSScriptRoot $file))
        $label=if($file.StartsWith('precision')){'B7'}else{'B9'}
        $reference=$null
        for($trial=1;$trial -le $Trials;$trial++){
            foreach($workers in 0,1,2,4){
                [IO.File]::WriteAllText($path,$body.Replace('integer benchmark_workers=0;',"integer benchmark_workers=$workers;"))
                $row=Invoke-Sample $path $workers $label
                if($null -eq $reference){$reference=$row.value}
                if($reference -cne $row.value){throw "Output changed for $file, workers $workers, trial $trial."}
                $row.file=$file
                $row.workers=$workers
                $row.trial=$trial
                $measurements.Add($row)
            }
        }
    }
} finally {
    foreach($file in $temporalFiles){[IO.File]::Delete($file)}
    [IO.Directory]::Delete($temporary)
}

$report=[ordered]@{
    runner_sha256=(Get-FileHash -LiteralPath $exe).Hash
    platform=[Runtime.InteropServices.RuntimeInformation]::OSDescription
    processor=[Microsoft.Win32.Registry]::GetValue('HKEY_LOCAL_MACHINE\HARDWARE\DESCRIPTION\System\CentralProcessor\0','ProcessorNameString','Unavailable')
    logical_processors=[Environment]::ProcessorCount
    native_openmp_threads=1
    measurements=@($measurements)
}
$report | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $OutputFile -Encoding UTF8