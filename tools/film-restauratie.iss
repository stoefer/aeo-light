#ifndef AppVersion
  #define AppVersion "3.1.108"
#endif
#ifndef SourceDir
  #define SourceDir "..\package\AEO-Light"
#endif
#ifndef PythonInstaller
  #define PythonInstaller "..\package\python-3.12.10-amd64.exe"
#endif

[Setup]
AppId={{8C3E6B21-7A54-4F0E-9C2B-1D6A4E8F0B17}
AppName=Film restauratie
AppVersion={#AppVersion}
AppPublisher=Film restauratie
DefaultDirName={localappdata}\Film restauratie
DefaultGroupName=Film restauratie
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=..
OutputBaseFilename=Film-restauratie-Setup
Compression=lzma
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\AEO-Light.exe
WizardStyle=modern
SetupLogging=yes

[Languages]
Name: "dutch"; MessagesFile: "compiler:Languages\Dutch.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#PythonInstaller}"; DestDir: "{tmp}"; DestName: "python-3.12.10-amd64.exe"; Flags: deleteafterinstall

[Icons]
Name: "{autoprograms}\Film restauratie"; Filename: "{app}\AEO-Light.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\Film restauratie"; Filename: "{app}\AEO-Light.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\AEO-Light.exe"; Description: "{cm:LaunchProgram,Film restauratie}"; Flags: nowait postinstall skipifsilent

[Code]
function PrepareRuntime: Boolean;
var
  ResultCode: Integer;
  Script: String;
  Installer: String;
begin
  Script := ExpandConstant('{app}\install-runtime.ps1');
  Installer := ExpandConstant('{tmp}\python-3.12.10-amd64.exe');
  Result := Exec('powershell.exe',
    '-NoProfile -ExecutionPolicy Bypass -File "' + Script + '" -PythonInstaller "' + Installer + '"',
    '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  if (not Result) or (ResultCode <> 0) then
  begin
    if ActiveLanguage = 'dutch' then
      MsgBox('Python 3.10 of nieuwer kon niet worden klaargezet. Frame crop heeft Python nodig. Zie install-runtime.log in de installatiemap.', mbError, MB_OK)
    else
      MsgBox('Python 3.10 or newer could not be prepared. Frame crop needs Python. See install-runtime.log in the install folder.', mbError, MB_OK);
    Result := True;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    PrepareRuntime;
end;
