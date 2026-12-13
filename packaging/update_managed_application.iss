// Verify all update paths and copy changed files to a hash-checked recovery run
// before Inno replaces the first payload file. Never terminate a running app.
procedure AssertTreeHasNoLinks(const Root: String);
var Directories: TStringList;Index: Integer;Current,Child: String;FindRec: TFindRec;
begin
  if not NoReparseAncestors(Root) then RaiseException('An install/workspace/shortcut ancestor is a junction or symbolic link.');
  if not DirExists(RuntimeFilePath(Root)) then Exit;
  Directories:=TStringList.Create;
  try
    Directories.Add(Root);Index:=0;
    while Index<Directories.Count do begin
      Current:=Directories[Index];Index:=Index+1;
      if not NoReparseAncestors(Current) then RaiseException('A directory changed to a link during validation.');
      if FindFirst(RuntimeFilePath(AddBackslash(Current)+'*'),FindRec) then begin
        try
          repeat
            if (FindRec.Name='.') or (FindRec.Name='..') then Continue;
            Child:=AddBackslash(Current)+FindRec.Name;
            if (FindRec.Attributes and $400)<>0 then RaiseException('Linked entries are not followed during installation or update.');
            if (FindRec.Attributes and $10)<>0 then Directories.Add(Child);
          until not FindNext(FindRec);
        finally FindClose(FindRec);end;
      end;
    end;
  finally Directories.Free;end;
end;

function OwnedApplicationDirectory(const Root: String): Boolean;
var Bytes: AnsiString;Lines: TStringList;
begin
  Result:=False;
  if not LoadStringFromFile(RuntimeFilePath(AddBackslash(Root)+'.pentarnion-install-owner'),Bytes) then Exit;
  Lines:=TStringList.Create;
  try
    Lines.Text:=UTF8Decode(Bytes);
    Result:=(Lines.Count>=3) and (Lines[0]='PentarnionStudioManagedInstall-v1') and
      (Lines[1]='D5143A9E-9981-4E20-A5D6-38DD0D19836E') and
      (CompareText(RemoveBackslashUnlessRoot(ExpandFileName(Lines[2])),RemoveBackslashUnlessRoot(ExpandFileName(Root)))=0);
  finally Lines.Free;end;
end;

function SafeApplicationDirectory(const Target: String): Boolean;
var FindRec: TFindRec;HasContent: Boolean;
begin
  Result:=False;if not PermittedApplicationRoot(Target) then Exit;
  HasContent:=False;
  if FindFirst(RuntimeFilePath(AddBackslash(Target)+'*'),FindRec) then begin
    try repeat if (FindRec.Name<>'.') and (FindRec.Name<>'..') then HasContent:=True;until not FindNext(FindRec);
    finally FindClose(FindRec);end;
  end;
  Result:=not HasContent or OwnedApplicationDirectory(Target);
end;

function RecoveryRun: String;
var Base,Candidate,Stamp: String;I: Integer;
begin
  Base:=ExpandConstant('{param:RECOVERYROOT|}');
  if Base='' then Base:=ExpandConstant('{localappdata}\Pentarnion Studio\InstallerRecovery');
  Base:=ExpandFileName(Base);
  if SameOrParentPath(ExpandConstant('{app}'),Base) then RaiseException('Installer recovery must remain outside the application folder.');
  if not NoReparseAncestors(Base) then RaiseException('Installer recovery has a linked ancestor.');
  if not ForceDirectories(RuntimeFilePath(Base)) then RaiseException('Cannot create installer recovery folder.');
  Stamp:=GetDateTimeString('yyyymmdd-hhnnss','-',':');
  for I:=0 to 1023 do begin
    Candidate:=AddBackslash(Base)+Stamp+'-'+IntToStr(I);
    if not DirExists(RuntimeFilePath(Candidate)) and CreateDir(RuntimeFilePath(Candidate)) then begin Result:=Candidate;Exit;end;
  end;
  RaiseException('Cannot allocate a unique installer recovery run.');
end;

var StaleMlPaths, StaleMlHashes: TArrayOfString;

function DecodeOwnedMlLine(const Row: String; var Relative, Digest: String): Boolean;
var Split, I: Integer; Prefix: String;
begin
  Result:=False;
  Split:=Pos('|',Row);
  if Split<2 then Exit;
  Relative:=Copy(Row,1,Split-1);
  Digest:=Lowercase(Copy(Row,Split+1,Length(Row)));
  Prefix:='bin\modules\ml\';
  if (Length(Relative)<=Length(Prefix)) or
     (CompareText(Copy(Relative,1,Length(Prefix)),Prefix)<>0) or
     (Relative[Length(Relative)]='\') or
     (Pos('\\',Relative)>0) or (Pos('\..\',Relative+'\')>0) or
     (Pos('\.\',Relative+'\')>0) or (Length(Digest)<>64) then Exit;
  for I:=1 to Length(Relative) do
    if Pos(Relative[I],'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789\_.+-')=0 then Exit;
  for I:=1 to Length(Digest) do
    if Pos(Digest[I],'abcdef0123456789')=0 then Exit;
  Result:=True;
end;

procedure AddStaleMlBackupRecords(const Root: String; var Records: TArrayOfString);
var Previous, Incoming: TArrayOfString; Names: TStringList;
    Receipt, Relative, Digest, Original: String; I, Position: Integer;
begin
  SetArrayLength(StaleMlPaths,0); SetArrayLength(StaleMlHashes,0);
  Receipt:=RuntimeFilePath(AddBackslash(Root)+'provenance\ml-owned-files.txt');
  if not FileExists(Receipt) then Exit; // Legacy installations never claimed ML files.
  if not LoadStringsFromFile(Receipt,Previous) then RaiseException('Cannot read the installed ML ownership record.');
  ExtractTemporaryFile('incoming-ml-owned-files.txt');
  if not LoadStringsFromFile(ExpandConstant('{tmp}\incoming-ml-owned-files.txt'),Incoming) then
    RaiseException('Cannot read the incoming ML ownership record.');
  if (GetArrayLength(Previous)<1) or (GetArrayLength(Incoming)<1) then
    RaiseException('Missing ML ownership record header.');
  if (Previous[0]<>'PentarnionMlOwnedFiles-v1') or (Incoming[0]<>'PentarnionMlOwnedFiles-v1') then
    RaiseException('Unknown ML ownership record format.');
  Names:=TStringList.Create;
  try
    for I:=1 to GetArrayLength(Incoming)-1 do begin
      if not DecodeOwnedMlLine(Incoming[I],Relative,Digest) then RaiseException('Invalid incoming ML runtime path.');
      Names.Add(Lowercase(Relative));
    end;
    for I:=1 to GetArrayLength(Previous)-1 do begin
      if not DecodeOwnedMlLine(Previous[I],Relative,Digest) then RaiseException('Invalid installed ML runtime path.');
      if Names.IndexOf(Lowercase(Relative))>=0 then Continue;
      Original:=RuntimeFilePath(AddBackslash(Root)+Relative);
      if not FileExists(Original) then Continue;
      Position:=GetArrayLength(StaleMlPaths);
      SetArrayLength(StaleMlPaths,Position+1); SetArrayLength(StaleMlHashes,Position+1);
      StaleMlPaths[Position]:=Relative; StaleMlHashes[Position]:=Digest;
      Position:=GetArrayLength(Records); SetArrayLength(Records,Position+1);
      Records[Position]:=Relative+'|0000000000000000000000000000000000000000000000000000000000000000';
    end;
  finally Names.Free; end;
end;

procedure RemoveStaleMlFiles;
var Root, Original: String; Index: Integer;
begin
  Root:=ExpandConstant('{app}');
  for Index:=0 to GetArrayLength(StaleMlPaths)-1 do begin
    Original:=AddBackslash(Root)+StaleMlPaths[Index];
    if not NoReparseAncestors(ExtractFileDir(Original)) then
      RaiseException('The ML runtime directory changed during setup.');
    if FileExists(RuntimeFilePath(Original)) then begin
      if ((RuntimeGetFileAttributes(RuntimeFilePath(Original)) and $400)<>0) or
         (Lowercase(GetSHA256OfFile(RuntimeFilePath(Original)))<>StaleMlHashes[Index]) then
        RaiseException('An obsolete ML runtime file changed after backup. Setup kept the file.');
      if not DeleteFile(RuntimeFilePath(Original)) then
        RaiseException('Cannot remove a backed-up obsolete ML runtime file.');
    end;
  end;
end;

var RetiredPythonPaths, RetiredPythonHashes: TArrayOfString;

function RetiredPythonDirectory(const Relative: String): Boolean;
var Folded: String;
begin
  Folded:=Lowercase(Relative);
  Result:=(Pos('toolchain\python\',Folded)=1) or
    (Pos('licenses\wheel-runtime-provenance\',Folded)=1) or
    (Pos('licenses\pentarnion\upstream-notices\python\',Folded)=1) or
    (Pos('licenses\pentarnion\upstream-notices\python-wheels\',Folded)=1);
end;

function ManifestString(const Row, Key: String): String;
var Prefix, Value: String; Stop: Integer;
begin
  Result:='';
  Prefix:='"'+Key+'": "';
  Value:=Trim(Row);
  if Pos(Prefix,Value)<>1 then Exit;
  Value:=Copy(Value,Length(Prefix)+1,Length(Value));
  Stop:=Pos('"',Value);
  if Stop>1 then Result:=Copy(Value,1,Stop-1);
end;

procedure AddRetiredPythonBackupRecords(const Root: String; var Records: TArrayOfString);
var Previous: TArrayOfString; I, J, Position: Integer;
    Receipt, Relative, Digest, Original, Normalized: String; Valid: Boolean;
begin
  SetArrayLength(RetiredPythonPaths,0); SetArrayLength(RetiredPythonHashes,0);
  Receipt:=RuntimeFilePath(AddBackslash(Root)+'installation-manifest.json');
  if not LoadStringsFromFile(Receipt,Previous) then Exit;
  for I:=0 to GetArrayLength(Previous)-3 do begin
    Relative:=ManifestString(Previous[I],'path');
    if Relative='' then Continue;
    StringChangeEx(Relative,'/','\',True);
    Normalized:=Lowercase(Relative);
    if not (RetiredPythonDirectory(Relative) or (Normalized='penta-python.exe') or
            (Normalized='provenance\python-dependencies.lock.json')) then Continue;
    if (Relative[Length(Relative)]='\') or (Pos('\\',Relative)>0) or
       (Pos('\..\','\'+Relative+'\')>0) or (Pos('\.\','\'+Relative+'\')>0) then Continue;
    Valid:=True;
    for J:=1 to Length(Relative) do
      if Pos(Relative[J],'abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789\_.+- ()')=0 then Valid:=False;
    // Audited installation manifests store the size between the path and digest.
    Digest:=Lowercase(ManifestString(Previous[I+2],'sha256'));
    if not Valid or (Length(Digest)<>64) then Continue;
    for J:=1 to Length(Digest) do
      if Pos(Digest[J],'abcdef0123456789')=0 then Valid:=False;
    if not Valid then Continue;
    Original:=RuntimeFilePath(AddBackslash(Root)+Relative);
    if not FileExists(Original) then Continue;
    if Lowercase(GetSHA256OfFile(Original))<>Digest then begin
      Log('Preserving a modified file from the earlier Python runtime: '+Relative);
      Continue;
    end;
    Position:=GetArrayLength(RetiredPythonPaths);
    SetArrayLength(RetiredPythonPaths,Position+1); SetArrayLength(RetiredPythonHashes,Position+1);
    RetiredPythonPaths[Position]:=Relative; RetiredPythonHashes[Position]:=Digest;
    Position:=GetArrayLength(Records); SetArrayLength(Records,Position+1);
    Records[Position]:=Relative+'|0000000000000000000000000000000000000000000000000000000000000000';
  end;
end;

procedure RemoveRetiredPythonFiles;
var Root, Relative, Original: String; I: Integer;
begin
  Root:=AddBackslash(ExpandConstant('{app}'));
  for I:=0 to GetArrayLength(RetiredPythonPaths)-1 do begin
    Relative:=RetiredPythonPaths[I];
    Original:=Root+Relative;
    if not NoReparseAncestors(ExtractFileDir(Original)) then
      RaiseException('An earlier Python runtime directory changed during setup.');
    if FileExists(RuntimeFilePath(Original)) then begin
      if ((RuntimeGetFileAttributes(RuntimeFilePath(Original)) and $400)<>0) or
         (Lowercase(GetSHA256OfFile(RuntimeFilePath(Original)))<>RetiredPythonHashes[I]) then begin
        Log('Preserving a file changed during the update: '+Relative);
        Continue;
      end;
      if not DeleteFile(RuntimeFilePath(Original)) then
        RaiseException('Cannot remove a backed-up file from the earlier Python runtime.');
    end;
    Relative:=ExtractFileDir(Relative);
    while RetiredPythonDirectory(AddBackslash(Relative)) do begin
      if not RemoveDir(RuntimeFilePath(Root+Relative)) then Break;
      Relative:=ExtractFileDir(Relative);
    end;
  end;
end;

procedure BackupReplacedApplicationFiles;
var Records: TArrayOfString;I,J,Separator: Integer;Relative,Expected,Original,Backup,Actual,Recovery,Manifest,Root: String;Handle: THandle;
begin
  Root:=ExpandConstant('{app}');
  if not OwnedApplicationDirectory(Root) then Exit;
  AssertTreeHasNoLinks(Root);
  ExtractTemporaryFile('incoming-file-hashes.txt');
  if not LoadStringsFromFile(ExpandConstant('{tmp}\incoming-file-hashes.txt'),Records) then RaiseException('Cannot read the incoming payload inventory.');
  AddStaleMlBackupRecords(Root,Records);
  AddRetiredPythonBackupRecords(Root,Records);
  Recovery:='';Manifest:='Pentarnion Studio verified pre-update recovery'+#13#10+'relative_path|saved_sha256'+#13#10;
  for I:=0 to GetArrayLength(Records)-1 do begin
    Separator:=Pos('|',Records[I]);if Separator<=1 then RaiseException('Invalid incoming payload inventory.');
    Relative:=Copy(Records[I],1,Separator-1);Expected:=Copy(Records[I],Separator+1,Length(Records[I]));
    if (Pos(':',Relative)>0) or (Relative[1]='\') or (Pos('\..\','\'+Relative+'\')>0) or (Pos('\.\','\'+Relative+'\')>0) or (Length(Expected)<>64) then RaiseException('Incoming payload inventory escaped the owned root.');
    Original:=AddBackslash(Root)+Relative;
    if not FileExists(RuntimeFilePath(Original)) then Continue;
    // Exclusive opening detects running executables, mapped DLLs and open
    // documentation. Refuse before replacing anything; never close the process.
    Handle:=RuntimeCreateFile(RuntimeFilePath(Original),$80000000,0,0,3,$80,0);
    if Handle=THandle(-1) then RaiseException('Close Studio, running calculations and documents from this installation before updating. No application file has been replaced.');
    RuntimeCloseHandle(Handle);
    Actual:=Lowercase(GetSHA256OfFile(RuntimeFilePath(Original)));
    for J:=0 to GetArrayLength(StaleMlPaths)-1 do
      if (CompareText(StaleMlPaths[J],Relative)=0) and (StaleMlHashes[J]<>Actual) then
        RaiseException('An obsolete ML runtime belongs to a modified installation. Move the modified file before switching profiles. No application file has been replaced.');
    if Actual=Lowercase(Expected) then Continue;
    if Recovery='' then Recovery:=RecoveryRun;
    Backup:=AddBackslash(Recovery)+Relative;
    if not ForceDirectories(RuntimeFilePath(ExtractFileDir(Backup))) or not CopyFile(RuntimeFilePath(Original),RuntimeFilePath(Backup),True) then RaiseException('Cannot back up the prior release; update stopped.');
    if Lowercase(GetSHA256OfFile(RuntimeFilePath(Backup)))<>Actual then RaiseException('Prior-release backup hash mismatch; update stopped.');
    Manifest:=Manifest+Relative+'|'+Actual+#13#10;
  end;
  if Recovery<>'' then begin
    if not SaveStringToFile(RuntimeFilePath(AddBackslash(Recovery)+'recovery-manifest.txt'),UTF8Encode(Manifest),False) then RaiseException('Cannot record verified backup; update stopped.');
    Log('Verified prior-release backup: '+Recovery);
  end;
end;
