param([Parameter(Mandatory=$true)][string]$RunDirectory, [int]$ExpectedRows = 10000)

$ErrorActionPreference = 'Stop'
$segments = Join-Path $RunDirectory 'live-coefficients.json.rows'
$reference = @(Get-Content -LiteralPath (Join-Path $RunDirectory 'serial-mixed-reference.csv') |
    ForEach-Object { ,@($_ -split ',' | ForEach-Object { [double]::Parse($_,[Globalization.CultureInfo]::InvariantCulture) }) })
if ($reference.Count -ne 8 -or @($reference | Where-Object Count -ne 9).Count -ne 0) {
    throw 'The serial reference must contain eight profiles of nine values.'
}

$seen = [Collections.Generic.HashSet[int]]::new()
$totalSteps = 0L
$totalRhs = 0L
foreach ($file in Get-ChildItem -LiteralPath $segments -Filter '*.json' -File) {
    $segment = Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json
    foreach ($entry in $segment.rows) {
        $actual = $entry.value.value
        if ($entry.row -lt 1 -or $entry.row -gt $ExpectedRows -or !$seen.Add($entry.row) -or
            $actual.row.value -ne $entry.row -or $actual.status.value -ne 'succeeded') {
            throw "Invalid ID, duplicate ID or unexpected status at row $($entry.row)."
        }
        $expected = $reference[($entry.row-1)%8]
        for ($column=0; $column -lt 2; ++$column) {
            if ($actual.coefficients.value[$column] -ne $expected[$column]) { throw "Coefficient mismatch at row $($entry.row)." }
        }
        $errorSquared = 0.0
        for ($column=0; $column -lt 5; ++$column) {
            $delta = $actual.endpoint.value[$column] - $expected[$column+2]
            $errorSquared += $delta*$delta
        }
        if ($errorSquared -gt 1e-18 -or $actual.steps.value -ne $expected[7] -or $actual.rhs_evaluations.value -ne $expected[8]) {
            throw "Endpoint or BDF work mismatch at row $($entry.row)."
        }
        $totalSteps += $actual.steps.value
        $totalRhs += $actual.rhs_evaluations.value
    }
}
if ($seen.Count -ne $ExpectedRows) { throw "Expected $ExpectedRows committed IDs, observed $($seen.Count)." }
"Verified $ExpectedRows serial-equivalent committed rows, $totalSteps BDF steps, $totalRhs RHS evaluations"
