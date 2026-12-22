; Conqueror's Engine: the Windows installer (Inno Setup 6). Built by the release workflow:
;   ISCC /DAppVersion=0.59.12 /DSourceDir=<the extracted editor archive: bin\ + Tools\> /DOutputDir=dist /DIconFile=<Conqueror.ico> windows.iss
; Installs for the current user without administrator rights by default (the user can pick "for all users" in the dialog). The start
; menu entry opens the Launcher (conquerorslauncher.exe), the project hub.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

[Setup]
AppId={{6D0E1B6C-3B0A-4C55-9F62-0C0A5E2B9A41}
AppName=Conqueror's Engine
AppVersion={#AppVersion}
AppPublisher=TurcoLabs
AppPublisherURL=https://github.com/conquerorsengine/conqueror
DefaultDirName={autopf}\Conqueror's Engine
DefaultGroupName=Conqueror's Engine
UninstallDisplayIcon={app}\bin\conquerorslauncher.exe
SetupIconFile={#IconFile}
OutputDir={#OutputDir}
OutputBaseFilename=conquerorsengine-setup-{#AppVersion}-windows-x86_64
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
WizardStyle=modern

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{group}\Conqueror's Launcher"; Filename: "{app}\bin\conquerorslauncher.exe"; WorkingDir: "{app}\bin"
Name: "{group}\Conqueror's Engine (editor)"; Filename: "{app}\bin\conquerorsengine.exe"; WorkingDir: "{app}\bin"
Name: "{autodesktop}\Conqueror's Launcher"; Filename: "{app}\bin\conquerorslauncher.exe"; WorkingDir: "{app}\bin"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"

[Run]
Filename: "{app}\bin\conquerorslauncher.exe"; Description: "Start Conqueror's Launcher"; WorkingDir: "{app}\bin"; Flags: nowait postinstall skipifsilent
