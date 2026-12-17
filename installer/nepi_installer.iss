#ifndef MyAppVersion
  #define MyAppVersion "0.1.0"
#endif
#ifndef DistDir
  #define DistDir "..\dist"
#endif

[Setup]
AppId={{A1B2C3D4-NEPI-4E5F-8A9B-C0D1E2F3A4B5}
AppName=Piano-SSM XL (nepi)
AppVersion={#MyAppVersion}
DefaultDirName={autopf}\Piano-SSM XL
DefaultGroupName=Piano-SSM XL
OutputDir=Output
OutputBaseFilename=Piano-SSM-XL-Setup-Win64
Compression=lzma
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "{#DistDir}\bin\*"; DestDir: "{app}\bin"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#DistDir}\vst3\*"; DestDir: "{commoncf64}\VST3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#DistDir}\models\*"; DestDir: "{commonappdata}\Piano-SSM XL\models"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#DistDir}\runtime\*"; DestDir: "{app}\bin"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\nepi Standalone"; Filename: "{app}\bin\nepi.exe"; Check: FileExists(ExpandConstant('{app}\bin\nepi.exe'))

[Code]
function FileExists(FileName: String): Boolean;
begin
  Result := FileExists(FileName);
end;
