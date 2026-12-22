#ifndef Stage
  #error Stage directory required
#endif
#define AppVersion GetFileVersion(Stage + "\Lume.exe")
#define MinimizeHost32Hash GetSHA256OfFile(Stage + "\LumeMinimizeHost32.exe")
#define MinimizeHook32Hash GetSHA256OfFile(Stage + "\LumeMinimizeHook32.dll")
#define MinimizeHost64Hash GetSHA256OfFile(Stage + "\LumeMinimizeHost64.exe")
#define MinimizeHook64Hash GetSHA256OfFile(Stage + "\LumeMinimizeHook64.dll")
; The identifier is repeated in the folder and DLL name. Limit their path length.
#define MinimizeGeneration Copy(LowerCase(GetSHA256OfString(MinimizeHost32Hash + MinimizeHook32Hash + MinimizeHost64Hash + MinimizeHook64Hash)), 1, 24)
#define MinimizeDir "minimize-animation\" + MinimizeGeneration
#define MinimizeHook32 "LumeMinimizeHook32-" + MinimizeGeneration + ".dll"
#define MinimizeHook64 "LumeMinimizeHook64-" + MinimizeGeneration + ".dll"
[Setup]
AppId=Lume.Desktop.Fork
AppName=Lume
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}
AppPublisher=Lume
DefaultDirName={localappdata}\Programs\Lume
DefaultGroupName=Lume
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
WizardStyle=modern
SetupIconFile=lume.ico
UninstallDisplayIcon={app}\Lume.exe
OutputBaseFilename=Lume-1.1.8-windows-x64-setup
Compression=lzma2
SolidCompression=yes
CloseApplications=yes
CloseApplicationsFilterExcludes=LumeMinimizeHook*.dll
RestartApplications=no
AppMutex=Local\LumeDesktopForkShell

[Languages]
Name: "chinesesimp"; MessagesFile: "installer-languages\ChineseSimplified.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; Explorer and other apps can retain the old hook after Lume exits. Install each
; companion bundle at its own path and keep an identical bundle on reinstall.
Source: "{#Stage}\LumeMinimizeHost32.exe"; DestDir: "{app}\{#MinimizeDir}"; Flags: ignoreversion; Check: InstallMinimizeFile('LumeMinimizeHost32.exe', '{#MinimizeHost32Hash}')
Source: "{#Stage}\LumeMinimizeHost64.exe"; DestDir: "{app}\{#MinimizeDir}"; Flags: ignoreversion; Check: InstallMinimizeFile('LumeMinimizeHost64.exe', '{#MinimizeHost64Hash}')
Source: "{#Stage}\LumeMinimizeHook32.dll"; DestDir: "{app}\{#MinimizeDir}"; DestName: "{#MinimizeHook32}"; Flags: ignoreversion; Check: InstallMinimizeFile('{#MinimizeHook32}', '{#MinimizeHook32Hash}')
Source: "{#Stage}\LumeMinimizeHook64.dll"; DestDir: "{app}\{#MinimizeDir}"; DestName: "{#MinimizeHook64}"; Flags: ignoreversion; Check: InstallMinimizeFile('{#MinimizeHook64}', '{#MinimizeHook64Hash}')
Source: "{#Stage}\*"; DestDir: "{app}"; Excludes: "LumeMinimizeHost32.exe,LumeMinimizeHost64.exe,LumeMinimizeHook32.dll,LumeMinimizeHook64.dll"; Flags: ignoreversion recursesubdirs createallsubdirs

[INI]
Filename: "{app}\minimize-animation.ini"; Section: "payload"; Key: "generation"; String: "{#MinimizeGeneration}"; Flags: uninsdeleteentry uninsdeletesectionifempty

[Icons]
Name: "{autoprograms}\Lume"; Filename: "{app}\Lume.exe"
Name: "{autodesktop}\Lume"; Filename: "{app}\Lume.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Lume.exe"; Description: "{cm:LaunchProgram,Lume}"; Flags: nowait postinstall skipifsilent

[Code]
function InstallMinimizeFile(Name, ExpectedHash: String): Boolean;
var
  Path: String;
begin
  Path := ExpandConstant('{app}\{#MinimizeDir}\') + Name;
  Result := True;
  if FileExists(Path) then
    Result := CompareText(GetSHA256OfFile(Path), ExpectedHash) <> 0;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Startup: String;
  ResultCode: Integer;
begin
  if CurUninstallStep = usUninstall then
    if RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'LumeDesktopFork', Startup) then
      if CompareText(Startup, ExpandConstant('"{app}\Lume.exe" --tray-only')) = 0 then begin
        RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'LumeDesktopFork');
        Exec(ExpandConstant('{sys}\schtasks.exe'), ExpandConstant('/Delete /TN "LumeDesktopFork Startup ({username})" /F'),
          '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
      end;
end;
