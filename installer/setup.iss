#define N "Shorts Generator"
#ifndef R
#define R ".."
#endif
[Setup]
AppId={{6E9C0C7A-3B2F-4C51-9E7D-9A1D2F0B7C31}
AppName={#N}
AppVersion=1.0.0
AppPublisher={#N}
DefaultDirName={commonpf64}\ShortsGenerator
DefaultGroupName={#N}
DisableProgramGroupPage=yes
OutputDir={#R}\dist\Installer
OutputBaseFilename=ShortsGenerator-Setup
SetupIconFile={#R}\assets\app.ico
UninstallDisplayIcon={app}\ShortsGenerator.exe
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Shortcuts:"
[Files]
Source: "{#R}\build\Release\ShortsGenerator.exe"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{group}\{#N}"; Filename: "{app}\ShortsGenerator.exe"
Name: "{group}\Uninstall {#N}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#N}"; Filename: "{app}\ShortsGenerator.exe"; Tasks: desktopicon
[Run]
Filename: "{app}\ShortsGenerator.exe"; Description: "Launch {#N}"; Flags: nowait postinstall skipifsilent
