; Windows installer for Nacre and Nacre Tune (Inno Setup 6). Built by the GitHub workflow:
;   iscc /DAppVersion=1.1.0 tools\installer.iss      (expects the plug-ins in dist\)
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#define Dist AddBackslash(SourcePath) + "..\dist"

[Setup]
AppId={{8C1F2B7E-5D3A-4E61-9B7C-2A4F6E1D9C30}
AppName=Nacre
AppVersion={#AppVersion}
AppPublisher=Nacre Audio
DefaultDirName={commoncf64}\VST3
DirExistsWarning=no
DisableProgramGroupPage=yes
UninstallFilesDir={autopf}\Nacre Audio\Uninstall
UninstallDisplayName=Nacre {#AppVersion}
OutputDir={#Dist}
OutputBaseFilename=Nacre-{#AppVersion}-Windows-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Messages]
SelectDirLabel3=Setup will install the VST3 plug-ins into this folder. FL Studio scans it by default.

[Types]
Name: "full"; Description: "Nacre and Nacre Tune"
Name: "custom"; Description: "Choose"; Flags: iscustom

[Components]
Name: "synth"; Description: "Nacre (wavetable synthesizer, VST3 instrument)"; Types: full custom
Name: "tune"; Description: "Nacre Tune (vocal pitch correction, VST3 effect)"; Types: full custom

[Files]
Source: "{#Dist}\Nacre.vst3\*"; DestDir: "{app}\Nacre.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion; Components: synth
Source: "{#Dist}\Nacre Tune.vst3\*"; DestDir: "{app}\Nacre Tune.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion; Components: tune

[InstallDelete]
Type: filesandordirs; Name: "{app}\Nacre.vst3"; Components: synth
Type: filesandordirs; Name: "{app}\Nacre Tune.vst3"; Components: tune

[Run]
Filename: "https://github.com/koebennett/nacre#load-it-in-fl-studio"; Description: "Open the FL Studio setup notes"; Flags: postinstall shellexec skipifsilent unchecked
