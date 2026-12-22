; STRATA - Windows installer (Inno Setup 6)
#ifndef StrataVer
  #define StrataVer "0.0.0"
#endif

[Setup]
AppId={{6B1E2C7A-5A61-4E7B-9C1F-57A7A7A0C0DE}
AppName=STRATA
AppVersion={#StrataVer}
AppPublisher=Strata Audio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir=..\..\dist-win
OutputBaseFilename=STRATA-{#StrataVer}-Windows-Setup
Compression=lzma2
SolidCompression=yes
UninstallDisplayName=STRATA (VST3)
WizardStyle=modern

[Languages]
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"

[InstallDelete]
; always replace the previous version completely
Type: filesandordirs; Name: "{commoncf64}\VST3\STRATA.vst3"

[Files]
Source: "..\..\build\STRATA_artefacts\Release\VST3\STRATA.vst3\*"; DestDir: "{commoncf64}\VST3\STRATA.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\STRATA.vst3"
