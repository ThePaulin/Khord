[Setup]
AppId=org.khord.plugin
AppName=Khord
AppVersion={#ProductVersion}
AppPublisher=Khord Project
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
UninstallFilesDir={app}\..\Khord\Uninstall
UninstallDisplayName=Khord VST3
OutputDir={#OutputFolder}
OutputBaseFilename=Khord-{#ProductVersion}-Windows-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Files]
Source: "{#Staging}\Khord.vst3\*"; DestDir: "{app}\Khord.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Staging}\Licenses\*"; DestDir: "{app}\..\Khord\Licenses"; Flags: ignoreversion
