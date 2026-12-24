; ASCII only. Inno Setup 6 per-user installer for TripPlanner ("Are We There Yet").
; Installs per user under %LOCALAPPDATA%\Programs\TripPlanner with no admin UAC prompt,
; closes and restarts running instances during silent in-app updates, and upgrades in place.

#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif

#ifndef StageDir
  #define StageDir "..\..\_work\stage-windows-x64"
#endif

#ifndef DistDir
  #define DistDir "..\..\_work\dist"
#endif

#define MyAppName "Are We There Yet"
#define MyAppExeName "TripPlannerApp.exe"
#define MyAppPublisher "KelbyVP"

[Setup]
AppId={{8F64B4A3-9C1E-4E7C-A9F5-61D42E9081C7}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={localappdata}\Programs\TripPlanner
DefaultGroupName={#MyAppName}
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
CloseApplications=force
RestartApplications=yes
DisableProgramGroupPage=yes
OutputDir={#DistDir}
OutputBaseFilename=TripPlanner-{#MyAppVersion}-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\{#MyAppExeName}
UninstallDisplayName={#MyAppName}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
