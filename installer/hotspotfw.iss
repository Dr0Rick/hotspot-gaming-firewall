; Hotspot Gaming Firewall
; Copyright (c) 2026 Dr0Rick
;
; Builds the installer. Needs Inno Setup 6 and a Release x64 build in bin\64:
;   & "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" installer\hotspotfw.iss

#define AppName "Hotspot Gaming Firewall"
#define AppShort "hotspotfw"
#define AppVersion "0.2.0"
#define AppPublisher "Dr0Rick"
#define AppUrl "https://github.com/Dr0Rick/hotspot-gaming-firewall"
#define AppExe "hotspotfw.exe"

[Setup]
AppId={{B7E4F1C2-6A3D-4E58-9C21-5D0A8F3B7E64}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}
AppUpdatesURL={#AppUrl}/releases
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
OutputDir=..\dist
OutputBaseFilename={#AppShort}-{#AppVersion}-setup
SetupIconFile=..\src\res\100.ico
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
; the program needs administrator rights to talk to the filtering platform, and it asks for
; them itself; installing into Program Files needs them too
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
CloseApplications=yes
RestartApplications=no
; the uninstaller removes what the program itself wrote for the user who ran it: its
; autostart value, its settings folder and its crash folder
UsedUserAreasWarning=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a shortcut on the desktop"; GroupDescription: "Shortcuts:"

[Files]
Source: "..\bin\64\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "Start {#AppName}"; Flags: nowait postinstall skipifsilent

[Registry]
; written by the "start with Windows" option; nothing is created here, it is only removed
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "{#AppName}"; Flags: dontcreatekey uninsdeletevalue

[UninstallRun]
; filters live in a dynamic session and go away with the process, so closing it is enough
Filename: "{sys}\taskkill.exe"; Parameters: "/f /im {#AppExe}"; Flags: runhidden; RunOnceId: "StopApp"
; the "skip the UAC prompt" option registers a task that starts the program elevated; left
; behind it would keep pointing at a path anyone could later put a file in
Filename: "{sys}\schtasks.exe"; Parameters: "/delete /tn ""{#AppShort}Task"" /f"; Flags: runhidden; RunOnceId: "RemoveTask"

[UninstallDelete]
Type: filesandordirs; Name: "{userappdata}\{#AppPublisher}\{#AppName}"
Type: dirifempty; Name: "{userappdata}\{#AppPublisher}"
Type: filesandordirs; Name: "{userdesktop}\{#AppShort}_crash"
