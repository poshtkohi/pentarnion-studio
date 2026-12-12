[CmdletBinding()]
param(
    [Parameter(Mandatory=$true,Position=0)][string]$Database,
    [Parameter(Mandatory=$true,Position=1)][string]$OutputLock
)
$ErrorActionPreference='Stop'

function Read-PackageDescriptions([string]$Archive) {
    # MSYS2 repository databases place a %FILENAME% field first in each
    # package desc member. Stream only those members without extracting files.
    $tarCommand=Get-Command tar -CommandType Application -ErrorAction Stop | Select-Object -First 1
    $tarVersion=@(& $tarCommand.Source --version)
    if($LASTEXITCODE -ne 0){throw 'Unable to identify the native tar command.'}
    $switch=if($tarVersion[0] -match '^GNU tar|^tar \(GNU tar\)'){'--wildcards'}else{'--include'}
    $argsForTar=@('-xOf',$Archive,$switch,'*/desc')
    $start=[Diagnostics.ProcessStartInfo]::new()
    $start.FileName=$tarCommand.Source
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.RedirectStandardOutput=$true
    $start.RedirectStandardError=$true
    $start.StandardOutputEncoding=[Text.UTF8Encoding]::new($false,$true)
    if($start.PSObject.Properties['ArgumentList']){
        foreach($argument in $argsForTar){$start.ArgumentList.Add($argument)}
    }else{
        # The archive has been resolved to an existing file. Older Windows
        # PowerShell exposes only the command line string for a native process.
        if($Archive.Contains('"')){throw 'Archive path cannot contain a double quote.'}
        $start.Arguments='-xOf "'+$Archive+'" '+$switch+' "*/desc"'
    }
    $process=[Diagnostics.Process]::Start($start)
    try {
        $errors=$process.StandardError.ReadToEndAsync()
        $content=$process.StandardOutput.ReadToEnd()
        $process.WaitForExit()
        if($process.ExitCode -ne 0){throw ('Could not read the MSYS2 database: '+$errors.GetAwaiter().GetResult())}
        return $content
    } finally {
        $process.Dispose()
    }
}

function Save-Package($Packages,$Fields) {
    foreach($required in @('FILENAME','NAME','VERSION','SHA256SUM','CSIZE','ISIZE')){
        if(!$Fields.ContainsKey($required) -or $Fields[$required].Count -ne 1){throw "Missing or invalid package metadata: $required"}
    }
    $name=$Fields['NAME'][0]
    if($Packages.ContainsKey($name)){throw "Duplicate package name: $name"}
    $Packages.Add($name,$Fields)
}

function Get-FirstField($Fields,[string]$Key) {
    if(!$Fields.ContainsKey($Key) -or $Fields[$Key].Count -ne 1){throw "Missing package metadata: $Key"}
    return $Fields[$Key][0]
}

function Get-FieldList($Fields,[string]$Key) {
    if($Fields.ContainsKey($Key)){foreach($value in $Fields[$Key]){ $value }}
}

function Select-Dependency([string]$Requirement) {
    $name=($Requirement -split '[<>=]',2)[0]
    if(!$packages.ContainsKey($name)){
        $choices=@()
        if($providers.ContainsKey($name)){$choices=@($providers[$name].ToArray())}
        $preferred=$prefix+'gcc-libs'
        if($name -ceq ($prefix+'cc-libs') -and $choices -ccontains $preferred){$name=$preferred}
        elseif($choices.Count -eq 1){$name=$choices[0]}
        else{throw "Ambiguous/missing provider for ${Requirement}: $($choices -join ', ')"}
    }
    if($selected.ContainsKey($name)){return}
    $fields=$packages[$name]
    $selected.Add($name,$fields)
    foreach($dependency in @(Get-FieldList $fields 'DEPENDS')){Select-Dependency $dependency}
}

# TryAdd was added to .NET Core. Keep the script usable under Windows
# PowerShell by using ContainsKey/Add in the parser's dictionaries.
$databaseFile=(Resolve-Path -LiteralPath $Database).ProviderPath
$lockFile=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputLock)
if($databaseFile -ieq $lockFile){throw 'The dependency lock destination must differ from the package database.'}
$packages=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
$fields=$null
$key=$null
foreach($line in ((Read-PackageDescriptions $databaseFile) -split '\r?\n')){
    if($line -ceq '%FILENAME%'){
        if($null -ne $fields){Save-Package $packages $fields}
        $fields=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    }
    if(!$line){continue}
    if($null -eq $fields){throw 'Expected a %FILENAME% field at the beginning of the package description.'}
    if($line -cmatch '^%([A-Z0-9_]+)%$'){
        $key=$Matches[1]
        if($fields.ContainsKey($key)){throw "Duplicate metadata field: $key"}
        $fields.Add($key,[Collections.Generic.List[string]]::new())
    }elseif($null -ne $key){
        $fields[$key].Add($line)
    }else{throw 'Package metadata value appears before its field name.'}
}
if($null -ne $fields){Save-Package $packages $fields}
if(!$packages.Count){throw 'No package descriptions were found.'}

$prefix='mingw-w64-ucrt-x86_64-'
$seeds=@('qt6-base','qt6-svg','cmake','ninja','gdb','eigen3','vtk','utf8cpp','exprtk','nlohmann-json') |
    ForEach-Object{$prefix+$_}
$providers=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
foreach($package in $packages.GetEnumerator()){
    foreach($provider in @(Get-FieldList $package.Value 'PROVIDES')){
        $name=($provider -split '[<>=]',2)[0]
        if(!$providers.ContainsKey($name)){$providers.Add($name,[Collections.Generic.List[string]]::new())}
        $providers[$name].Add($package.Key)
    }
}

$selected=[Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
foreach($seedPackage in $seeds){Select-Dependency $seedPackage}
[string[]]$sortedNames=@($selected.Keys)
[Array]::Sort($sortedNames,[StringComparer]::Ordinal)
$repository='https://repo.msys2.org/mingw/ucrt64/'
$downloadBytes=[long]0
$installedBytes=[long]0
$entries=@(
    foreach($name in $sortedNames){
        $fields=$selected[$name]
        $filename=Get-FirstField $fields 'FILENAME'
        $download=[long](Get-FirstField $fields 'CSIZE')
        $installed=[long](Get-FirstField $fields 'ISIZE')
        $downloadBytes+=$download
        $installedBytes+=$installed
        [ordered]@{
            name=$name
            version=Get-FirstField $fields 'VERSION'
            filename=$filename
            url=$repository+$filename
            sha256=Get-FirstField $fields 'SHA256SUM'
            licenses=@(Get-FieldList $fields 'LICENSE')
            upstream=@(Get-FieldList $fields 'URL')
            dependencies=@(Get-FieldList $fields 'DEPENDS')
            download_bytes=$download
            installed_bytes=$installed
        }
    }
)
$lock=[ordered]@{
    schema_version=1
    repository=$repository
    database_sha256=(Get-FileHash -LiteralPath $databaseFile -Algorithm SHA256).Hash.ToLowerInvariant()
    compiler='Existing MSYS2 UCRT64 GCC; set PENTA_MSYS2_ROOT if not C:/msys64'
    seeds=@($seeds)
    packages=$entries
}
[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($lockFile))|Out-Null
[IO.File]::WriteAllText($lockFile,($lock | ConvertTo-Json -Depth 6)+[char]10,[Text.UTF8Encoding]::new($false))
$seedVersions=[ordered]@{}
foreach($seedPackage in $seeds){$seedVersions[$seedPackage]=Get-FirstField $selected[$seedPackage] 'VERSION'}
[ordered]@{packages=$entries.Count;download_MB=[Math]::Round($downloadBytes/1e6,1);
    installed_MB=[Math]::Round($installedBytes/1e6,1);seeds=$seedVersions} | ConvertTo-Json -Depth 3
