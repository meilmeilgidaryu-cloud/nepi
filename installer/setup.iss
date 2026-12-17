; Piano-SSM XL (nepi) — one-click Windows x64 installer
; Builds with ISCC:
;   ISCC /DMyAppVersion=0.1.0 /DDistDir=...\dist /DRepoRoot=... installer\setup.iss

#ifndef MyAppVersion
  #define MyAppVersion "0.1.0"
#endif
#ifndef DistDir
  #define DistDir "..\dist"
#endif
#ifndef RepoRoot
  #define RepoRoot ".."
#endif

[Setup]
AppId={{A1B2C3D4-NEPI-4E5F-8A9B-C0D1E2F3A4B5}
AppName=Piano-SSM XL (nepi)
AppVersion={#MyAppVersion}
AppPublisher=nepi
AppPublisherURL=https://github.com/meilmeilgidaryu-cloud/nepi
DefaultDirName={autopf}\Piano-SSM XL
DefaultGroupName=Piano-SSM XL
DisableProgramGroupPage=no
OutputDir=Output
OutputBaseFilename=Piano-SSM-XL-Setup-Win64
Compression=lzma2/ultra64
SolidCompression=yes
DiskSpanning=yes
DiskSliceSize=2100000000
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName=Piano-SSM XL (nepi)
VersionInfoVersion={#MyAppVersion}.0
SetupLogging=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional icons:"; Flags: unchecked

[Files]
; Standalone + bundled DLLs
Source: "{#DistDir}\bin\*"; DestDir: "{app}\bin"; Flags: ignoreversion recursesubdirs createallsubdirs

; VST3 bundle -> common 64-bit VST3 folder
Source: "{#DistDir}\vst3\*"; DestDir: "{commoncf64}\VST3"; Flags: ignoreversion recursesubdirs createallsubdirs

; Multi-Head weights + manifest
Source: "{#DistDir}\models\*"; DestDir: "{commonappdata}\Piano-SSM XL\models"; Flags: ignoreversion recursesubdirs createallsubdirs

; ORT / redistributable payload (optional copies next to app)
Source: "{#DistDir}\runtime\*"; DestDir: "{app}\bin"; Flags: ignoreversion skipifsourcedoesntexist

; VC++ Redistributable bootstrapper (from repo deps collected by fetch script)
Source: "{#RepoRoot}\deps\vcredist\vc_redist.x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall skipifsourcedoesntexist

[Icons]
Name: "{group}\nepi Standalone"; Filename: "{app}\bin\nepi.exe"; WorkingDir: "{app}\bin"
Name: "{autodesktop}\nepi Standalone"; Filename: "{app}\bin\nepi.exe"; WorkingDir: "{app}\bin"; Tasks: desktopicon
Name: "{group}\Uninstall Piano-SSM XL"; Filename: "{uninstallexe}"

[Run]
; Silent VC++ runtime install when bootstrapper was packaged
Filename: "{tmp}\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing Visual C++ Redistributable..."; Flags: waituntilterminated skipifdoesntexist
Filename: "{app}\bin\nepi.exe"; Description: "Launch nepi Standalone"; Flags: nowait postinstall skipifsilent skipifdoesntexist

[Code]
function InitializeSetup(): Boolean;
begin
  Result := True;
end;
