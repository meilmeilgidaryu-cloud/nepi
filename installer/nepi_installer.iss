; nepi — Piano-SSM XL integrated Windows installer (Inno Setup 6)
; Built by GitHub Actions on windows-latest
;
; Command-line defines expected from CI:
;   /DMyAppVersion=0.1.0
;   /DDistDir=C:\full\path\to\dist

#ifndef MyAppVersion
  #define MyAppVersion "0.1.0"
#endif

#ifndef DistDir
  #define DistDir "..\dist"
#endif

#define MyAppName "nepi Piano-SSM XL"
#define MyAppPublisher "nepi"
#define MyAppURL "https://github.com/meilmeilgidaryu-cloud/nepi"
#define MyAppExeName "nepi.exe"

[Setup]
AppId={{A7E3C1D2-9F40-4B2E-8C1A-NEPI44KHZMH}}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={autopf}\nepi
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
LicenseFile=
OutputDir=Output
OutputBaseFilename=Piano-SSM-XL-Setup-Win64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayIcon={app}\bin\{#MyAppExeName}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "korean"; MessagesFile: "compiler:Languages\Korean.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "vst3"; Description: "Install VST3 plugin"; GroupDescription: "Plugins"; Flags: checkedonce

[Files]
; Standalone + runtime
Source: "{#DistDir}\bin\*"; DestDir: "{app}\bin"; Flags: ignoreversion recursesubdirs createallsubdirs
; Multi-Head weights (placeholders in stage 1; real weights later)
Source: "{#DistDir}\models\*"; DestDir: "{app}\models"; Flags: ignoreversion recursesubdirs createallsubdirs
; Extra runtime copy
Source: "{#DistDir}\runtime\*"; DestDir: "{app}\runtime"; Flags: ignoreversion recursesubdirs createallsubdirs; Check: DirExists(ExpandConstant('{#DistDir}\runtime'))
; VST3 bundle
Source: "{#DistDir}\vst3\nepi.vst3\*"; DestDir: "{commoncf64}\VST3\nepi.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs; Tasks: vst3

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\bin\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\bin\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\bin\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[Code]
function DirExists(Dir: String): Boolean;
begin
  Result := DirExists(Dir);
end;
