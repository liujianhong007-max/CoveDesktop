[Setup]
AppId={{870A113D-0AB7-462E-B688-D04B88245027}
AppName=泊岸桌面
AppVersion={#ReleaseVersion}
VersionInfoVersion={#ReleaseVersion}
VersionInfoDescription=泊岸桌面安装程序（含动态壁纸播放器）
AppPublisher=Cove Desktop
DefaultDirName={localappdata}\Programs\CoveDesktop
DisableDirPage=no
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputFolder}
OutputBaseFilename=CoveDesktop-{#ReleaseVersion}-x64-Full-Setup
SetupIconFile=native-rebuild\packaging\cove.ico
UninstallDisplayIcon={app}\CoveDesktop.exe
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
CloseApplications=no
RestartApplications=no
Uninstallable=not ExtractOnly
CreateUninstallRegKey=not ExtractOnly
ShowLanguageDialog=no
DisableWelcomePage=yes
SetupLogging=no

[Languages]
Name: "zhcn"; MessagesFile: "native-rebuild\packaging\installer-languages\ChineseSimplified.isl"

[Tasks]
Name: "desktop"; Description: "创建桌面快捷方式"; GroupDescription: "快捷方式"

[Dirs]
Name: "{app}\ui-recovery"; Flags: setntfscompression

[Files]
Source: "build-artifacts\native-rebuild\release\LumeSetupShutdown.exe"; Flags: dontcopy
Source: "{#WebSetup}"; Flags: dontcopy
Source: "{#PackageDir}\*"; Excludes: "\ui-recovery\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#PackageDir}\ui-recovery\*"; DestDir: "{app}\ui-recovery"; Flags: ignoreversion recursesubdirs createallsubdirs setntfscompression

[InstallDelete]
Type: files; Name: "{app}\ui-recovery\assets\fonts\Anurati.otf"; Check: RetiredAsset('ui-recovery\assets\fonts\Anurati.otf', '9B6C41CB089EA9F682F177D2A5DC21E1828C39E6F20B9A4C11D999DE912E00C3')
Type: files; Name: "{app}\ui-recovery\assets\fonts\Futurist Fixed-width.ttf"; Check: RetiredAsset('ui-recovery\assets\fonts\Futurist Fixed-width.ttf', 'FA56B33C155DA968B982129F945A985637BBDE3C6A132930D1F2CA21857F902A')
Type: files; Name: "{app}\ui-recovery\assets\fonts\GeosansLight.ttf"; Check: RetiredAsset('ui-recovery\assets\fonts\GeosansLight.ttf', 'EA0832B1A549C82AB2A0945FF456C41D134478A8337E1CF0201806BF84A96F40')
Type: files; Name: "{app}\ui-recovery\assets\fonts\Ruthligos.ttf"; Check: RetiredAsset('ui-recovery\assets\fonts\Ruthligos.ttf', '3F080183223F55CC36EAEE935541EFA906386724F8DF69E1A2CEB3FC24F7AD99')
Type: files; Name: "{app}\ui-recovery\assets\notifications\off-work-squidward.png"; Check: RetiredAsset('ui-recovery\assets\notifications\off-work-squidward.png', '17D67FA370C9D46EB83371B586FF97C33B6CC2111BC73AD5099859E0B6702A88')
Type: files; Name: "{app}\ui-recovery\assets\notifications\off-work-squidward.wav"; Check: RetiredAsset('ui-recovery\assets\notifications\off-work-squidward.wav', 'F388DE714B023581CE957B60AB5BF13E160E8F6DFBCDD834BA31230E4D884AB1')
Type: files; Name: "{app}\ui\assets\fonts\Anurati.otf"; Check: RetiredAsset('ui\assets\fonts\Anurati.otf', '9B6C41CB089EA9F682F177D2A5DC21E1828C39E6F20B9A4C11D999DE912E00C3')
Type: files; Name: "{app}\ui\assets\fonts\Futurist Fixed-width.ttf"; Check: RetiredAsset('ui\assets\fonts\Futurist Fixed-width.ttf', 'FA56B33C155DA968B982129F945A985637BBDE3C6A132930D1F2CA21857F902A')
Type: files; Name: "{app}\ui\assets\fonts\GeosansLight.ttf"; Check: RetiredAsset('ui\assets\fonts\GeosansLight.ttf', 'EA0832B1A549C82AB2A0945FF456C41D134478A8337E1CF0201806BF84A96F40')
Type: files; Name: "{app}\ui\assets\fonts\Ruthligos.ttf"; Check: RetiredAsset('ui\assets\fonts\Ruthligos.ttf', '3F080183223F55CC36EAEE935541EFA906386724F8DF69E1A2CEB3FC24F7AD99')
Type: files; Name: "{app}\ui\assets\notifications\off-work-squidward.png"; Check: RetiredAsset('ui\assets\notifications\off-work-squidward.png', '17D67FA370C9D46EB83371B586FF97C33B6CC2111BC73AD5099859E0B6702A88')
Type: files; Name: "{app}\ui\assets\notifications\off-work-squidward.wav"; Check: RetiredAsset('ui\assets\notifications\off-work-squidward.wav', 'F388DE714B023581CE957B60AB5BF13E160E8F6DFBCDD834BA31230E4D884AB1')
Type: files; Name: "{app}\ui\assets\cove\pulse.jpg"; Check: IsRetiredPoster('ui')
Type: files; Name: "{app}\ui-recovery\assets\cove\pulse.jpg"; Check: IsRetiredPoster('ui-recovery')
Type: files; Name: "{app}\wallpaper-runtime\VALIDATION-ONLY.txt"; Check: IsPreviousNotice

[Icons]
Name: "{userprograms}\泊岸桌面"; Filename: "{app}\CoveDesktop.exe"; WorkingDir: "{app}"; Check: not ExtractOnly
Name: "{userdesktop}\泊岸桌面"; Filename: "{app}\CoveDesktop.exe"; WorkingDir: "{app}"; Tasks: desktop; Check: not ExtractOnly

[Run]
Filename: "{app}\CoveDesktop.exe"; WorkingDir: "{app}"; Parameters: "--tray-only"; Flags: nowait; Check: ResumeAfterUpdate
Filename: "{app}\CoveDesktop.exe"; WorkingDir: "{app}"; Description: "启动泊岸桌面"; Flags: postinstall nowait skipifsilent; Check: CanLaunch

[Code]
var
  Old32, Old64: String;
  UpdateStopped, Finished: Boolean;

function ParkHook(const Name: String; var Previous: String): Boolean;
var
  FilePath, Backup: String;
  Index: Integer;
begin
  Result := True;
  FilePath := ExpandConstant('{app}\') + Name;
  if not FileExists(FilePath) then exit;
  // Explorer and other windows can keep the image mapped after the host exits.
  // Rename in place. Never terminate these unrelated processes.
  Index := 0;
  repeat
    Backup := FilePath + '.cove-old-' + IntToStr(Index);
    Index := Index + 1;
  until (not FileExists(Backup)) or (Index > 1000);
  Result := (not FileExists(Backup)) and RenameFile(FilePath, Backup);
  if Result then Previous := Backup;
end;

procedure SettleHook(const Name: String; var Previous: String);
var
  FilePath: String;
begin
  if Previous = '' then exit;
  FilePath := ExpandConstant('{app}\') + Name;
  if not FileExists(FilePath) then begin
    if not RenameFile(Previous, FilePath) then Log('Restore failed: ' + Previous);
  end else if Finished then begin
    if not DeleteFile(Previous) then Log('Still mapped: ' + Previous);
  end;
  Previous := '';
end;

procedure SettleHooks;
begin
  SettleHook('LumeMinimizeHook32.dll', Old32);
  SettleHook('LumeMinimizeHook64.dll', Old64);
end;

function ExtractOnly: Boolean;
begin
  Result := ExpandConstant('{param:COVEEXTRACT|0}') = '1';
end;

function CanLaunch: Boolean;
begin
  Result := not ExtractOnly and not CheckForMutexes('Local\LumeNativeShell1021');
end;

function IsUpdate: Boolean;
begin
  Result := ExpandConstant('{param:COVEUPDATE|0}') = '1';
end;

function ResumeAfterUpdate: Boolean;
begin
  Result := IsUpdate and CanLaunch;
end;

function HasWebView: Boolean;
var
  Key, Version: String;
begin
  Key := 'Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}';
  Result := (RegQueryStringValue(HKLM32,Key,'pv',Version) or RegQueryStringValue(HKCU,Key,'pv',Version))
    and (Version <> '') and (Version <> '0.0.0.0');
end;

function RetiredAsset(Name, KnownHash: String): Boolean;
var
  Path: String;
begin
  Result := False;
  Path := ExpandConstant('{app}\') + Name;
  if not ExtractOnly and FileExists(Path) then
    try
      Result := CompareText(GetSHA256OfFile(Path), KnownHash) = 0;
    except
      Log('Preserving unreadable asset: ' + Name);
    end;
end;

function IsRetiredPoster(Folder: String): Boolean;
var
  Path: String;
begin
  Path := ExpandConstant('{app}\') + Folder + '\assets\cove\pulse.jpg';
  Result := False;
  if FileExists(Path) then
    Result := CompareText(GetSHA256OfFile(Path), '5E25732777FDCED9C1EDF8816CE1CF44FCFDCFAC36E38DEE4870AA2DEF870231') = 0;
end;

function IsPreviousNotice: Boolean;
var
  Path: String;
begin
  Result := False;
  Path := ExpandConstant('{app}\wallpaper-runtime\VALIDATION-ONLY.txt');
  if FileExists(Path) then
    Result := CompareText(GetSHA256OfFile(Path), 'CAC3BB9B1EDBD92870190EDF3553FC1208EFFE953DEE8883E89017BD094743BA') = 0;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Code: Integer;
  Dir: String;
begin
  Result := '';
  Dir := ExpandConstant('{app}');
  if FileExists(Dir+'\LumeShell.exe') then begin
    Result := '请选择独立目录，避免覆盖已有的其他桌面程序。';
    exit;
  end;
  if not ExtractOnly and not HasWebView then begin
    ExtractTemporaryFile('MicrosoftEdgeWebView2Setup.exe');
    if not Exec(ExpandConstant('{tmp}\MicrosoftEdgeWebView2Setup.exe'), '/silent /install',
        '', SW_HIDE, ewWaitUntilTerminated, Code) or not HasWebView then begin
      Result := '请联网安装 Microsoft Edge WebView2 Runtime 后重试。';
      exit;
    end;
  end;
  if IsUpdate and not ExtractOnly then begin
    if not FileExists(Dir+'\CoveDesktop.exe') then begin
      Result := '找不到原安装目录，请手动安装。';
      exit;
    end;
    ExtractTemporaryFile('LumeSetupShutdown.exe');
    if not Exec(ExpandConstant('{tmp}\LumeSetupShutdown.exe'), '--close-cove "' + Dir + '"',
      '', SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then begin
      Result := '泊岸未能正常退出。请退出后重试。';
      exit;
    end;
    UpdateStopped := True;
  end;
  if FileExists(Dir+'\CoveDesktop.exe') and not ExtractOnly and CheckForMutexes('Local\LumeNativeShell1021') then
    Result := '请先从托盘退出正在运行的泊岸桌面或冲突的桌面程序，然后重试。';
  if Result <> '' then exit;
  if FileExists(Dir+'\CoveDesktop.exe') then begin
    if (not ParkHook('LumeMinimizeHook32.dll', Old32)) or
       (not ParkHook('LumeMinimizeHook64.dll', Old64)) then begin
      SettleHooks;
      Result := '无法更新窗口动画文件。请确认安装目录可写后再试。';
    end;
  end;
end;

procedure CurStepChanged(Step: TSetupStep);
begin
  if Step = ssPostInstall then begin
    Finished := True;
    SettleHooks;
  end;
end;

procedure DeinitializeSetup;
var
  Code: Integer;
begin
  SettleHooks;
  if UpdateStopped and not Finished and CanLaunch and FileExists(ExpandConstant('{app}\CoveDesktop.exe')) then
    Exec(ExpandConstant('{app}\CoveDesktop.exe'), '--tray-only', ExpandConstant('{app}'), SW_SHOWNORMAL, ewNoWait, Code);
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpFinished) and not CanLaunch and not ExtractOnly then
    WizardForm.FinishedLabel.Caption := '安装完成。请先从托盘退出正在运行的泊岸桌面或冲突的桌面程序，再从开始菜单打开新安装的泊岸桌面。';
end;



