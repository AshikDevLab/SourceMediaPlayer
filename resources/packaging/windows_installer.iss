#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif

[Setup]
AppId={{org.aisdevlab.SourceMediaPlayer}}
AppName=SourceMediaPlayer
AppVersion={#MyAppVersion}
AppPublisher=AisDevLab
AppPublisherURL=https://github.com/AshikDevLab/SourceMediaPlayer
AppSupportURL=https://github.com/AshikDevLab/SourceMediaPlayer/issues
DefaultDirName={autopf}\SourceMediaPlayer
DefaultGroupName=SourceMediaPlayer
AllowNoIcons=yes
LicenseFile=..\..\LICENSE
OutputDir=..\..\build\packages
OutputBaseFilename=SourceMediaPlayer-{#MyAppVersion}-Windows-x64-Setup
SetupIconFile=..\desktop\org.aisdevlab.SourceMediaPlayer.ico
UninstallDisplayIcon={app}\sourcemediaplayer.exe
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\..\dist\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\SourceMediaPlayer"; Filename: "{app}\sourcemediaplayer.exe"
Name: "{group}\{cm:UninstallProgram,SourceMediaPlayer}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\SourceMediaPlayer"; Filename: "{app}\sourcemediaplayer.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\sourcemediaplayer.exe"; Description: "{cm:LaunchProgram,SourceMediaPlayer}"; Flags: nowait postinstall skipifsilent
