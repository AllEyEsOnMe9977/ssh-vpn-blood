; Minimal SSH VPN (Blood Native) - Robust Windows Installer
; Built with Inno Setup 6.7.x. Zero-UAC per-user install by default so
; config.json, proxy_backup.json, and logs\ remain writable and private.

#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif
#ifndef MySourceDir
  #define MySourceDir "..\dist"
#endif
#ifndef MyOutputDir
  #define MyOutputDir "..\release"
#endif

#define MyAppName "Minimal SSH VPN"
#define MyAppPublisher "AllEyEsOnMe9977"
#define MyAppURL "https://github.com/AllEyEsOnMe9977/ssh-vpn-blood"
#define MyAppId "{{8E4C9A21-7B3F-4D62-A19E-5F2B8C1D4E3A}"
#define MyUninstallRegKey "Software\Microsoft\Windows\CurrentVersion\Uninstall\{8E4C9A21-7B3F-4D62-A19E-5F2B8C1D4E3A}_is1"
#define MyAppRegKey "Software\AllEyEsOnMe9977\MinimalSshVpn"

[Setup]
AppId={#MyAppId}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} v{#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}/issues
AppUpdatesURL={#MyAppURL}/releases
VersionInfoVersion={#MyAppVersion}.0
VersionInfoProductName={#MyAppName}
VersionInfoProductVersion={#MyAppVersion}.0
VersionInfoDescription={#MyAppName} Installer (Blood Native)
VersionInfoCompany={#MyAppPublisher}
VersionInfoCopyright=Copyright (C) 2026 {#MyAppPublisher}

; Per-user zero-UAC install so config.json and logs\ are always writable
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\Minimal SSH VPN
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=auto
UsePreviousAppDir=yes
UsePreviousTasks=yes
AllowNoIcons=yes

; Target modern 64-bit Windows 10/11
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763

; Blood SSH VPN dark-slate theme
WizardStyle=modern dark slate
SetupIconFile=..\assets\app.ico
UninstallDisplayIcon={app}\ssh-vpn.exe
UninstallDisplayName={#MyAppName}
WizardImageFile=assets\wizard-sidebar.png
WizardSmallImageFile=assets\wizard-header.png
WizardImageStretch=yes
; Inno Setup uses $BBGGRR byte order: #0F172A -> $2A170F
WizardImageBackColor=$2A170F
WizardSmallImageBackColor=$2A170F

; Robust packaging & lifecycle
Compression=lzma2/ultra64
SolidCompression=yes
SetupMutex=MinimalSshVpnSetupMutex
CloseApplications=yes
CloseApplicationsFilter=*.exe
RestartApplications=no
ChangesEnvironment=yes
SetupLogging=yes
OutputDir={#MyOutputDir}
OutputBaseFilename=Minimal-SSH-VPN-Setup-v{#MyAppVersion}-x64

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Messages]
WelcomeLabel1=Welcome to [name] Setup
WelcomeLabel2=This will install [name/ver] (native Blood x64 runtime, zero third-party DLLs) on your computer.%n%nExisting config.json and session logs are preserved automatically during upgrades.%n%nClick Next to continue, or Cancel to exit Setup.
FinishedHeadingLabel=Completing [name] Setup
FinishedLabelNoIcons=Setup has finished installing [name/ver].%n%nUse the desktop app or ssh-vpn-cli to connect through Windows built-in OpenSSH.
FinishedLabel=Setup has finished installing [name/ver].%n%nYou can launch Minimal SSH VPN from the Start Menu, Desktop shortcut, or via ssh-vpn-cli in your terminal.

[Types]
Name: "full"; Description: "Full installation (GUI + CLI)"
Name: "compact"; Description: "Compact installation (GUI only)"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "gui"; Description: "Minimal SSH VPN Desktop App (ssh-vpn.exe)"; Types: full compact custom; Flags: fixed
Name: "cli"; Description: "Console CLI Tool (ssh-vpn-cli.exe)"; Types: full custom

[Tasks]
Name: "desktopicon"; Description: "Create a &Desktop shortcut"; GroupDescription: "Shortcuts:"
Name: "addtopath"; Description: "Add install folder to user &PATH (for ssh-vpn-cli)"; GroupDescription: "Integration:"; Components: cli
Name: "startup"; Description: "Launch Minimal SSH VPN when Windows starts"; GroupDescription: "Integration:"; Flags: unchecked

[Files]
; NOTE: config.json, proxy_backup.json, and logs\ are NEVER bundled.
Source: "{#MySourceDir}\ssh-vpn.exe"; DestDir: "{app}"; Components: gui; Flags: ignoreversion
Source: "{#MySourceDir}\ssh-vpn-cli.exe"; DestDir: "{app}"; Components: cli; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\VERSION"; DestDir: "{app}"; Flags: ignoreversion

[Dirs]
; Preserved across upgrades; optional removal handled in CurUninstallStepChanged / /PURGE.
Name: "{app}\logs"; Flags: uninsneveruninstall

[Icons]
Name: "{group}\Minimal SSH VPN"; Filename: "{app}\ssh-vpn.exe"; Components: gui
Name: "{group}\Minimal SSH VPN Logs"; Filename: "{app}\logs"
Name: "{group}\Uninstall Minimal SSH VPN"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Minimal SSH VPN"; Filename: "{app}\ssh-vpn.exe"; Components: gui; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "MinimalSshVpn"; ValueData: """{app}\ssh-vpn.exe"" --minimized"; Tasks: startup; Flags: uninsdeletevalue
Root: HKCU; Subkey: "{#MyAppRegKey}"; ValueType: string; ValueName: "InstallDir"; ValueData: "{app}"; Flags: uninsdeletekey
Root: HKCU; Subkey: "{#MyAppRegKey}"; ValueType: string; ValueName: "Version"; ValueData: "{#MyAppVersion}"; Flags: uninsdeletekey

[Run]
Filename: "{app}\ssh-vpn.exe"; Description: "Launch Minimal SSH VPN"; Flags: nowait postinstall skipifsilent; Components: gui

[Code]
const
  WM_CLOSE = $0010;

// Parse up to 3 numeric SemVer segments ("1.2.3" -> [1,2,3])
procedure ParseSemVer(const S: string; var Major, Minor, Patch: Integer);
var
  Clean, Part: string;
  P, DashPos: Integer;
begin
  Major := 0;
  Minor := 0;
  Patch := 0;
  Clean := Trim(S);
  if (Length(Clean) > 0) and ((Clean[1] = 'v') or (Clean[1] = 'V')) then
    Delete(Clean, 1, 1);
  DashPos := Pos('-', Clean);
  if DashPos > 0 then
    Clean := Copy(Clean, 1, DashPos - 1);

  P := Pos('.', Clean);
  if P > 0 then
  begin
    Part := Copy(Clean, 1, P - 1);
    Major := StrToIntDef(Part, 0);
    Clean := Copy(Clean, P + 1, Length(Clean));
    P := Pos('.', Clean);
    if P > 0 then
    begin
      Part := Copy(Clean, 1, P - 1);
      Minor := StrToIntDef(Part, 0);
      Clean := Copy(Clean, P + 1, Length(Clean));
      P := Pos('.', Clean);
      if P > 0 then
        Part := Copy(Clean, 1, P - 1)
      else
        Part := Clean;
      Patch := StrToIntDef(Part, 0);
    end
    else
      Minor := StrToIntDef(Clean, 0);
  end
  else
    Major := StrToIntDef(Clean, 0);
end;

function CompareSemVer(const A, B: string): Integer;
var
  AMaj, AMin, APat, BMaj, BMin, BPat: Integer;
begin
  ParseSemVer(A, AMaj, AMin, APat);
  ParseSemVer(B, BMaj, BMin, BPat);
  if AMaj <> BMaj then Result := AMaj - BMaj
  else if AMin <> BMin then Result := AMin - BMin
  else Result := APat - BPat;
end;

function HasOpenSshClient(): Boolean;
var
  SshSys: string;
begin
  SshSys := ExpandConstant('{sys}\OpenSSH\ssh.exe');
  if FileExists(SshSys) then
  begin
    Result := True;
    exit;
  end;
  if FileExists(ExpandConstant('{sysnative}\OpenSSH\ssh.exe')) then
  begin
    Result := True;
    exit;
  end;
  Result := FileSearch('ssh.exe', GetEnv('PATH')) <> '';
end;

function IsImageRunning(const ImageName: string): Boolean;
var
  TmpFile: string;
  Lines: TArrayOfString;
  ResultCode, I: Integer;
  Needle: string;
begin
  Result := False;
  TmpFile := ExpandConstant('{tmp}\vpn_proc_check.txt');
  if Exec(ExpandConstant('{sys}\cmd.exe'),
          '/C tasklist /FI "IMAGENAME eq ' + ImageName + '" /NH > "' + TmpFile + '" 2>&1',
          '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
  begin
    if LoadStringsFromFile(TmpFile, Lines) then
    begin
      Needle := Lowercase(ImageName);
      for I := 0 to GetArrayLength(Lines) - 1 do
      begin
        if Pos(Needle, Lowercase(Lines[I])) > 0 then
        begin
          Result := True;
          break;
        end;
      end;
    end;
    DeleteFile(TmpFile);
  end;
end;

function CloseRunningApp(const Silent: Boolean): Boolean;
var
  GuiRunning, CliRunning: Boolean;
  Wnd: HWND;
  ResultCode, WaitMs: Integer;
begin
  Result := True;
  GuiRunning := IsImageRunning('ssh-vpn.exe');
  CliRunning := IsImageRunning('ssh-vpn-cli.exe');
  if (not GuiRunning) and (not CliRunning) then
    exit;

  if not Silent then
  begin
    if MsgBox('Minimal SSH VPN is currently running.' + #13#10 + #13#10 +
              'Setup needs to close it gracefully (so Windows proxy settings are restored) before continuing.' + #13#10 +
              'Close it now?', mbConfirmation, MB_YESNO) <> IDYES then
    begin
      Result := False;
      exit;
    end;
  end;

  // Attempt graceful close first so the app restores Windows proxy cleanly
  if GuiRunning then
  begin
    Wnd := FindWindowByWindowName('Minimal SSH VPN');
    if Wnd <> 0 then
      PostMessage(Wnd, WM_CLOSE, 0, 0);
    Exec(ExpandConstant('{sys}\taskkill.exe'), '/IM ssh-vpn.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  end;
  if CliRunning then
    Exec(ExpandConstant('{sys}\taskkill.exe'), '/IM ssh-vpn-cli.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);

  WaitMs := 0;
  while (WaitMs < 5000) and (IsImageRunning('ssh-vpn.exe') or IsImageRunning('ssh-vpn-cli.exe')) do
  begin
    Sleep(250);
    WaitMs := WaitMs + 250;
  end;

  // Force-terminate only if still alive after 5s graceful wait
  if IsImageRunning('ssh-vpn.exe') then
    Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM ssh-vpn.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  if IsImageRunning('ssh-vpn-cli.exe') then
    Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM ssh-vpn-cli.exe', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);

  Sleep(300);
end;

function InitializeSetup(): Boolean;
var
  InstalledVer: string;
begin
  Result := True;

  if not HasOpenSshClient() then
  begin
    if not WizardSilent() then
    begin
      if MsgBox('Windows OpenSSH Client (ssh.exe) was not detected on this system.' + #13#10 + #13#10 +
                'Minimal SSH VPN requires built-in OpenSSH to establish tunnels. You can enable it anytime in an elevated PowerShell:' + #13#10 +
                '  Add-WindowsCapability -Online -Name OpenSSH.Client~~~~0.0.1.0' + #13#10 + #13#10 +
                'Continue installation anyway?', mbInformation, MB_YESNO) <> IDYES then
      begin
        Result := False;
        exit;
      end;
    end;
  end;

  if RegQueryStringValue(HKCU, '{#MyUninstallRegKey}', 'DisplayVersion', InstalledVer) then
  begin
    if CompareSemVer('{#MyAppVersion}', InstalledVer) < 0 then
    begin
      if not WizardSilent() then
      begin
        if MsgBox('A newer version (v' + InstalledVer + ') of Minimal SSH VPN is already installed.' + #13#10 + #13#10 +
                  'Do you want to downgrade to v{#MyAppVersion}?', mbConfirmation, MB_YESNO or MB_DEFBUTTON2) <> IDYES then
        begin
          Result := False;
          exit;
        end;
      end;
    end;
  end;
end;

function IsDirWritable(const TargetDir: string): Boolean;
var
  ProbeDir, ProbeFile: string;
begin
  Result := False;
  ProbeDir := RemoveBackslashUnlessRoot(TargetDir);
  while (Length(ProbeDir) > 0) and (not DirExists(ProbeDir)) do
  begin
    if ExtractFileDir(ProbeDir) = ProbeDir then
      break;
    ProbeDir := ExtractFileDir(ProbeDir);
  end;
  if not DirExists(ProbeDir) then
    exit;

  ProbeFile := AddBackslash(ProbeDir) + '.minimal_ssh_vpn_write_test.tmp';
  if SaveStringToFile(ProbeFile, 'ok', False) then
  begin
    DeleteFile(ProbeFile);
    Result := True;
  end;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if CurPageID = wpSelectDir then
  begin
    if not IsDirWritable(WizardDirValue) then
    begin
      MsgBox('The selected folder is not writable by your user account:' + #13#10 +
             '  ' + WizardDirValue + #13#10 + #13#10 +
             'Minimal SSH VPN stores config.json and logs\ beside the executable.' + #13#10 +
             'Please choose a writable per-user directory (such as the default folder).',
             mbError, MB_OK);
      Result := False;
    end;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): string;
begin
  Result := '';
  if not CloseRunningApp(WizardSilent()) then
    Result := 'Installation cancelled because Minimal SSH VPN is still running.';
end;

function NormalizePathSegment(const Seg: string): string;
begin
  Result := Lowercase(RemoveBackslashUnlessRoot(Trim(Seg)));
end;

procedure AddDirToUserPath(const DirToAdd: string);
var
  CurrentPath, NormTarget, Remaining, Seg: string;
  SemiPos: Integer;
begin
  NormTarget := NormalizePathSegment(DirToAdd);
  if not RegQueryStringValue(HKCU, 'Environment', 'Path', CurrentPath) then
    CurrentPath := '';

  Remaining := CurrentPath;
  while Length(Remaining) > 0 do
  begin
    SemiPos := Pos(';', Remaining);
    if SemiPos > 0 then
    begin
      Seg := Copy(Remaining, 1, SemiPos - 1);
      Remaining := Copy(Remaining, SemiPos + 1, Length(Remaining));
    end
    else
    begin
      Seg := Remaining;
      Remaining := '';
    end;
    if NormalizePathSegment(Seg) = NormTarget then
      exit; // Already present
  end;

  if (Length(CurrentPath) > 0) and (CurrentPath[Length(CurrentPath)] <> ';') then
    CurrentPath := CurrentPath + ';';
  CurrentPath := CurrentPath + RemoveBackslashUnlessRoot(DirToAdd);
  RegWriteExpandStringValue(HKCU, 'Environment', 'Path', CurrentPath);
end;

procedure RemoveDirFromUserPath(const DirToRemove: string);
var
  CurrentPath, NewPath, NormTarget, Remaining, Seg: string;
  SemiPos: Integer;
  Changed: Boolean;
begin
  if not RegQueryStringValue(HKCU, 'Environment', 'Path', CurrentPath) then
    exit;

  NormTarget := NormalizePathSegment(DirToRemove);
  NewPath := '';
  Changed := False;
  Remaining := CurrentPath;

  while Length(Remaining) > 0 do
  begin
    SemiPos := Pos(';', Remaining);
    if SemiPos > 0 then
    begin
      Seg := Copy(Remaining, 1, SemiPos - 1);
      Remaining := Copy(Remaining, SemiPos + 1, Length(Remaining));
    end
    else
    begin
      Seg := Remaining;
      Remaining := '';
    end;

    if Trim(Seg) = '' then
      continue;

    if NormalizePathSegment(Seg) = NormTarget then
    begin
      Changed := True;
      continue;
    end;

    if NewPath <> '' then
      NewPath := NewPath + ';';
    NewPath := NewPath + Seg;
  end;

  if Changed then
    RegWriteExpandStringValue(HKCU, 'Environment', 'Path', NewPath);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    if WizardIsComponentSelected('cli') and WizardIsTaskSelected('addtopath') then
      AddDirToUserPath(ExpandConstant('{app}'));
  end;
end;

function HasPurgeFlag(): Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
  begin
    if CompareText(ParamStr(I), '/PURGE') = 0 then
    begin
      Result := True;
      exit;
    end;
  end;
end;

function InitializeUninstall(): Boolean;
begin
  Result := CloseRunningApp(UninstallSilent());
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  AppDir, BackupFile, CliExe: string;
  ResultCode: Integer;
  PurgeData: Boolean;
begin
  AppDir := ExpandConstant('{app}');

  // Safety recovery: BEFORE deleting binaries, restore Windows proxy ONLY if proxy_backup.json exists
  if CurUninstallStep = usUninstall then
  begin
    BackupFile := AddBackslash(AppDir) + 'proxy_backup.json';
    CliExe := AddBackslash(AppDir) + 'ssh-vpn-cli.exe';
    if FileExists(BackupFile) and FileExists(CliExe) then
    begin
      Exec(CliExe, '--restore-proxy', AppDir, SW_HIDE, ewWaitUntilTerminated, ResultCode);
    end;
  end;

  if CurUninstallStep = usPostUninstall then
  begin
    RemoveDirFromUserPath(AppDir);

    PurgeData := HasPurgeFlag();
    if (not PurgeData) and (not UninstallSilent()) then
    begin
      if FileExists(AddBackslash(AppDir) + 'config.json') or FileExists(AddBackslash(AppDir) + 'usage.json') or DirExists(AddBackslash(AppDir) + 'logs') then
      begin
        PurgeData := MsgBox('Do you also want to delete your saved VPN configuration (config.json), usage history (usage.json), and session logs (logs\)?' + #13#10 + #13#10 +
                            'Choose No to keep them for future reinstalls.',
                            mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
      end;
    end;

    if PurgeData then
    begin
      DeleteFile(AddBackslash(AppDir) + 'config.json');
      DeleteFile(AddBackslash(AppDir) + 'usage.json');
      DeleteFile(AddBackslash(AppDir) + 'known_hosts');
      DeleteFile(AddBackslash(AppDir) + 'proxy_backup.json');
      DelTree(AddBackslash(AppDir) + 'logs', True, True, True);
      RemoveDir(AppDir);
    end;
  end;
end;
