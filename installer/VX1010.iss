#define AppName "VX-1010 Vocoder"
#define AppVersion "1.0.0"
#define AppExe "VX-1010 Vocoder.exe"

[Setup]
AppId={{8C3F2A61-4E7D-4B19-9A55-0D2E6B1F7C34}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Norrsken
DefaultDirName={autopf}\Norrsken\VX-1010
DefaultGroupName=Norrsken
OutputDir=..\dist
OutputBaseFilename=VX-1010-{#AppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayIcon={app}\{#AppExe}

[Tasks]
Name: "desktopicon"; Description: "Create a desktop icon for the standalone app"; GroupDescription: "Additional icons:"

[Files]
Source: "..\build\VX1010_artefacts\Release\VST3\VX-1010 Vocoder.vst3\*"; DestDir: "{commoncf64}\VST3\VX-1010 Vocoder.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\build\VX1010_artefacts\Release\Standalone\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "Start the VX-1010 standalone app"; Flags: nowait postinstall skipifsilent
