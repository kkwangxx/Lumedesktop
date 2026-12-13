#ifndef Stage
  #error Stage directory required
#endif
#define AppVersion GetFileVersion(Stage + "\Lume.exe")
[Setup]
AppId=Lume.Desktop.Fork
AppName=Lume
AppVersion={#AppVersion}
AppPublisher=Lume
DefaultDirName={localappdata}\Programs\LumeDesktopFork
DefaultGroupName=Lume
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
WizardStyle=modern
SetupIconFile=lume.ico
UninstallDisplayIcon={app}\Lume.exe
OutputBaseFilename=Lume-1.1.7-windows-x64-setup
Compression=lzma2
SolidCompression=yes
CloseApplications=yes
RestartApplications=no
AppMutex=Local\LumeDesktopForkShell

[Languages]
Name: "chinesesimp"; MessagesFile: "installer-languages\ChineseSimplified.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#Stage}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Lume"; Filename: "{app}\Lume.exe"
Name: "{autodesktop}\Lume"; Filename: "{app}\Lume.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Lume.exe"; Description: "{cm:LaunchProgram,Lume}"; Flags: nowait postinstall skipifsilent

[Code]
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
