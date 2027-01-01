[Setup]
AppName=泊岸桌面增量更新
AppVersion={#Target}
DefaultDirName={localappdata}\Programs\CoveDesktop
UsePreviousAppDir=no
DisableDirPage=no
DisableProgramGroupPage=yes
DirExistsWarning=no
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Uninstallable=no
CreateUninstallRegKey=no
CloseApplications=no
RestartApplications=no
SetupMutex=CoveDesktopDeltaInstall
OutputDir={#Out}
OutputBaseFilename=CoveDesktop-{#Base}-to-{#Target}-x64-Delta
SetupIconFile=native-rebuild\packaging\cove.ico
Compression=lzma2/max
SolidCompression=yes
SetupLogging=no
[Languages]
Name: "zhcn"; MessagesFile: "native-rebuild\packaging\installer-languages\ChineseSimplified.isl"
[Files]
Source: "build-artifacts\native-rebuild\release\LumeSetupShutdown.exe"; Flags: dontcopy
Source: "{#Bundle}\inventory.txt"; Flags: dontcopy
Source: "{#Bundle}\*.payload"; Flags: dontcopy

[Code]
var
  Inventory: TArrayOfString;
  Dir, SaveDir, Marker: String;
  CheckOnly, Undo, Stopped, SafeToStart: Boolean;
  Outcome: Integer;

function MoveFileEx(OldName, NewName: String; Flags: Cardinal): Boolean;
  external 'MoveFileExW@kernel32.dll stdcall';
function Attr(Name: String): Cardinal;
  external 'GetFileAttributesW@kernel32.dll stdcall';

function HasHash(Path, Expected: String): Boolean;
begin
  Result := False;
  try
    if FileExists(Path) then Result := CompareText(GetSHA256OfFile(Path),Expected)=0;
  except
    Log('Unable to verify '+Path);
  end;
end;

function OldHash(I: Integer): String;
begin Result := Copy(Inventory[I],1,64); end;
function NewHash(I: Integer): String;
begin Result := Copy(Inventory[I],66,64); end;
function PathOf(I: Integer): String;
begin Result := Dir+'\'+Copy(Inventory[I],131,4096); end;
function Backup(I: Integer): String;
begin Result := SaveDir+'\'+IntToStr(I)+'.original'; end;
function Payload(I: Integer): String;
begin Result := ExpandConstant('{tmp}\')+IntToStr(I)+'.payload'; end;

function SafePath(Path: String): Boolean;
var Parent: String;
begin
  Result := False;
  while Length(Path)>=Length(Dir) do begin
    if Attr(Path)<>$FFFFFFFF then
      if (Attr(Path) and $400)<>0 then exit;
    if CompareText(Path,Dir)=0 then begin Result := True; exit; end;
    Parent := ExtractFileDir(Path);
    if Parent=Path then exit;
    Path := Parent;
  end;
end;

function VerifyTree(After: Boolean): Boolean;
var I: Integer;
    Hash: String;
begin
  Result := False;
  for I:=0 to GetArrayLength(Inventory)-1 do begin
    if After then Hash:=NewHash(I) else Hash:=OldHash(I);
    if not SafePath(PathOf(I)) or not HasHash(PathOf(I),Hash) then begin
      Log('Inventory mismatch '+PathOf(I)); exit;
    end;
  end;
  Result := True;
end;

function ReplaceOne(I: Integer; Source, Hash: String): Boolean;
var Temp: String;
begin
  Result:=False;
  Temp:=SaveDir+'\'+IntToStr(I)+'.swap';
  if not SafePath(Temp) or not SafePath(PathOf(I)) then exit;
  if FileExists(Temp) and (not DeleteFile(Temp)) then exit;
  if not FileCopy(Source,Temp,True) or not HasHash(Temp,Hash) then exit;
  Result:=MoveFileEx(Temp,PathOf(I),9) and HasHash(PathOf(I),Hash);
end;

function ValidBackup: Boolean;
var I: Integer;
begin
  Result:=False;
  for I:=0 to GetArrayLength(Inventory)-1 do
    if OldHash(I)<>NewHash(I) then
      if not SafePath(Backup(I)) or not HasHash(Backup(I),OldHash(I)) then exit;
  Result:=True;
end;

function Restore: Boolean;
var I: Integer;
begin
  Result:=False;
  if not ValidBackup then exit;
  for I:=0 to GetArrayLength(Inventory)-1 do
    if OldHash(I)<>NewHash(I) then
      if not HasHash(PathOf(I),OldHash(I)) then
        if not ReplaceOne(I,Backup(I),OldHash(I)) then exit;
  if not VerifyTree(False) then exit;
  Result:=not FileExists(Marker) or DeleteFile(Marker);
end;

function ApplyDelta: Boolean;
var I: Integer;
begin
  Result:=False;
  if not ForceDirectories(SaveDir) or not SafePath(SaveDir) then exit;
  for I:=0 to GetArrayLength(Inventory)-1 do
    if OldHash(I)<>NewHash(I) then begin
      if not SafePath(Backup(I)) then exit;
      if not HasHash(Backup(I),OldHash(I)) then begin
        if FileExists(Backup(I)) then exit;
        if not FileCopy(PathOf(I),Backup(I),True) then exit;
      end;
    end;
  if not ValidBackup then exit;
  if not SaveStringToFile(Marker,'{#Base} -> {#Target}',False) then exit;
  SafeToStart:=False;
  for I:=0 to GetArrayLength(Inventory)-1 do
    if OldHash(I)<>NewHash(I) then begin
      if not ReplaceOne(I,Payload(I),NewHash(I)) then exit;
    end;
  Result:=VerifyTree(True) and DeleteFile(Marker);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var I, Code: Integer;
    Pending: Boolean;
begin
  Result:='增量文件校验失败，请使用完整安装包。';
  Dir:=RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  SaveDir:=Dir+'\.cove-rollback-{#Base}-{#Target}';
  Marker:=SaveDir+'\in-progress';
  CheckOnly:=ExpandConstant('{param:COVECHECK|0}')='1';
  Undo:=ExpandConstant('{param:COVEROLLBACK|0}')='1';
  if not SafePath(Marker) then exit;
  ExtractTemporaryFile('inventory.txt');
  if not HasHash(ExpandConstant('{tmp}\inventory.txt'),'{#InventoryHash}') then exit;
  if not LoadStringsFromFile(ExpandConstant('{tmp}\inventory.txt'),Inventory) then exit;
  Pending:=FileExists(Marker);
  if Pending then begin
    if not ValidBackup or CheckOnly then exit;
    for I:=0 to GetArrayLength(Inventory)-1 do
      if not SafePath(PathOf(I)) or
        (not HasHash(PathOf(I),OldHash(I)) and not HasHash(PathOf(I),NewHash(I))) then exit;
  end else if not VerifyTree(Undo) then exit;
  if Undo and not ValidBackup then exit;
  if not Undo and not Pending then begin
    ExtractTemporaryFiles('*.payload');
    for I:=0 to GetArrayLength(Inventory)-1 do
      if OldHash(I)<>NewHash(I) then
        if not HasHash(Payload(I),NewHash(I)) then exit;
  end;
  if CheckOnly then begin Outcome:=31; Result:=''; exit; end;
  if ExpandConstant('{param:COVEUPDATE|0}')='1' then begin
    ExtractTemporaryFile('LumeSetupShutdown.exe');
    if not Exec(ExpandConstant('{tmp}\LumeSetupShutdown.exe'),'--close-cove "'+Dir+'"',
      '',SW_HIDE,ewWaitUntilTerminated,Code) or (Code<>0) then begin
      Result:='请先退出泊岸，再重试。'; exit;
    end;
    Stopped:=True;
  end;
  if Pending or Undo then begin
    if not SaveStringToFile(Marker,'rollback',False) then exit;
    SafeToStart:=Restore;
    if not SafeToStart then begin Result:='恢复未完成。请关闭占用文件的程序后重试。'; exit; end;
    if Pending and not Undo then Outcome:=32;
    Result:=''; exit;
  end;
  SafeToStart:=True;
  try
    if ApplyDelta then begin SafeToStart:=True; Result:=''; exit; end;
  except
    Log('Update failed. Restoring original files.');
  end;
  if FileExists(Marker) then SafeToStart:=Restore;
  if SafeToStart then Result:='更新失败，已保留原版本。'
  else Result:='文件正在使用。请退出相关程序，重新运行此更新包恢复原版。';
end;

function GetCustomSetupExitCode: Integer;
begin Result:=Outcome; end;

procedure DeinitializeSetup;
var Code: Integer;
begin
  if Stopped and SafeToStart then
    Exec(Dir+'\CoveDesktop.exe','--tray-only',Dir,SW_SHOWNORMAL,ewNoWait,Code);
end;
