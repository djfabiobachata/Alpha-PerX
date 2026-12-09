; Inno Setup script for Alpha PerX (VST3 + Standalone, Windows x64)
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\build\AlphaPerX_artefacts\Release"
#endif

[Setup]
AppId={{3E7B9A52-6C1D-4F08-9A7E-5B2D8C41F0A7}
AppName=Alpha PerX
AppVersion={#AppVersion}
AppPublisher=Alpha
AppPublisherURL=https://github.com/djfabiobachata/Alpha-PerX
DefaultDirName={autopf}\Alpha PerX
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=Alpha-PerX-v{#AppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
PrivilegesRequired=admin
UninstallDisplayName=Alpha PerX
UninstallDisplayIcon={app}\Alpha PerX.exe
WizardStyle=modern

[Files]
Source: "{#SourceDir}\VST3\Alpha PerX.vst3\*"; DestDir: "{commoncf64}\VST3\Alpha PerX.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#SourceDir}\Standalone\Alpha PerX.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Alpha PerX"; Filename: "{app}\Alpha PerX.exe"
Name: "{autodesktop}\Alpha PerX"; Filename: "{app}\Alpha PerX.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut for the standalone app"; Flags: unchecked

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Alpha PerX.vst3"
