; Build with .\build.ps1 -Setup. Include only the production codec bundle.
#define Binary AddBackslash(SourcePath) + "..\dist\ImageViewer.exe"
#define ViewerVersion GetFileProductVersion(Binary)
#define PictureID "ImageViewer.Native.Picture"
#define AppKey "ImageViewer.Native"
; The optional integration test redirects every shell entry away from Explorer.
#ifdef TestShell
  #define AppIdentity "{{01197D99-5F18-4163-B34C-1252D524C493}"
  #define Software "Software\ImageViewer.SetupTest.01197D99"
  #define Programs "{app}\Test Programs"
  #define Desktop "{app}\Test Desktop"
#else
  #define AppIdentity "{{2DFB3518-EF85-4F29-9B8D-EEE016D83563}"
  #define Software "Software"
  #define Programs "{userprograms}"
  #define Desktop "{userdesktop}"
#endif

[Setup]
AppId={#AppIdentity}
AppName=Image Viewer
AppVersion={#ViewerVersion}
AppVerName=Image Viewer {#ViewerVersion}
VersionInfoVersion={#GetVersionNumbersString(Binary)}
VersionInfoProductName=Image Viewer
VersionInfoDescription=Image Viewer Setup
VersionInfoProductVersion={#GetVersionNumbersString(Binary)}
VersionInfoTextVersion={#ViewerVersion}
VersionInfoProductTextVersion={#ViewerVersion}
SourceDir=..
OutputDir=.
OutputBaseFilename=ImageViewer-{#ViewerVersion}-Setup-x64
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.22000
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\Image Viewer
UsePreviousAppDir=yes
DisableProgramGroupPage=yes
DisableWelcomePage=yes
DisableReadyPage=yes
UsePreviousTasks=yes
Uninstallable=not IsPortableUpdate
CreateUninstallRegKey=not IsPortableUpdate
UninstallDisplayName=Image Viewer
UninstallDisplayIcon={app}\ImageViewer.exe
SetupIconFile=assets\viewer.ico
WizardStyle=modern dark
WizardImageFile=.build\setup-logo-128.png
WizardSmallImageFile=.build\setup-logo-48.png
WizardImageStretch=no
WizardImageBackColor=#1C1F26
Compression=lzma2/max
SolidCompression=yes
CloseApplications=yes
RestartApplications=no
#ifndef TestShell
ChangesAssociations=yes
#endif

[Messages]
WizardSelectDir=Install Image Viewer
SelectDirDesc=Choose where to install Image Viewer for your Windows account.
WizardSelectTasks=Shortcuts and File Explorer
SelectTasksDesc=Choose how you want to open Image Viewer.
SelectTasksLabel2=Your default photo app will stay the same. You can change it later in Windows Settings.
FinishedHeadingLabel=Image Viewer is ready
FinishedLabel=Image Viewer {#ViewerVersion} has been installed for your Windows account.
FinishedLabelNoIcons=Image Viewer {#ViewerVersion} has been installed for your Windows account.

[Tasks]
Name: "startmenu"; Description: "Add Image Viewer to the &Start menu"; Check: not IsPortableUpdate
Name: "desktopicon"; Description: "Create a &desktop shortcut"; Flags: unchecked; Check: not IsPortableUpdate
Name: "openwith"; Description: "Show Image Viewer in &Open with for supported pictures"; Check: not IsPortableUpdate

[Files]
Source: "dist\ImageViewer.exe"; DestDir: "{app}"; Flags: replacesameversion
Source: "dist\ThirdPartyNotices.txt"; DestDir: "{app}"; Flags: ignoreversion
#include "..\.build\viewer-files.iss"

[Icons]
Name: "{#Programs}\Image Viewer"; Filename: "{app}\ImageViewer.exe"; WorkingDir: "{app}"; Tasks: startmenu
Name: "{#Desktop}\Image Viewer"; Filename: "{app}\ImageViewer.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Registry]
#ifdef TestShell
Root: HKCU; Subkey: "{#Software}"; Flags: uninsdeletekeyifempty
Root: HKCU; Subkey: "{#Software}\Classes"; Flags: uninsdeletekeyifempty
#endif
; A distinct ProgID leaves Windows' existing Applications\ImageViewer.exe
; entry, extension defaults and UserChoice values alone.
Root: HKCU; Subkey: "{#Software}\Classes\{#PictureID}"; ValueType: string; ValueData: "Picture"; Flags: uninsdeletekey; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\{#PictureID}\DefaultIcon"; ValueType: string; ValueData: """{app}\ImageViewer.exe"",0"; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\{#PictureID}\Application"; ValueType: string; ValueName: "ApplicationName"; ValueData: "Image Viewer"; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\{#PictureID}\Application"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: """{app}\ImageViewer.exe"",0"; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\{#PictureID}\shell\open\command"; ValueType: string; ValueData: """{app}\ImageViewer.exe"" ""%1"""; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\{#AppKey}"; Flags: uninsdeletekeyifempty; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\{#AppKey}\Capabilities"; ValueType: string; ValueName: "ApplicationName"; ValueData: "Image Viewer"; Flags: uninsdeletekey; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\{#AppKey}\Capabilities"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "Open, browse, rotate and copy pictures."; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\{#AppKey}\Capabilities"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: """{app}\ImageViewer.exe"",0"; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\RegisteredApplications"; ValueType: string; ValueName: "{#AppKey}"; ValueData: "{#Software}\{#AppKey}\Capabilities"; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: openwith

#include "..\.build\viewer-formats.iss"
#define Index
#sub RegisterExtension
Root: HKCU; Subkey: "{#Software}\Classes\{#Extensions[Index]}"; Flags: uninsdeletekeyifempty; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\{#Extensions[Index]}\OpenWithProgids"; ValueType: string; ValueName: "{#PictureID}"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\{#AppKey}\Capabilities\FileAssociations"; ValueType: string; ValueName: "{#Extensions[Index]}"; ValueData: "{#PictureID}"; Tasks: openwith
#endsub
#for {Index = 0; Index < DimOf(Extensions); Index++} RegisterExtension

[Run]
Filename: "{app}\ImageViewer.exe"; WorkingDir: "{app}"; Description: "&Launch Image Viewer"; Flags: nowait postinstall skipifsilent; Check: not IsUpdate
#ifdef TestShell
Filename: "{app}\ImageViewer.exe"; WorkingDir: "{app}"; Flags: nowait runhidden; Check: ShouldRestartViewer
#else
Filename: "{app}\ImageViewer.exe"; WorkingDir: "{app}"; Flags: nowait; Check: ShouldRestartViewer
#endif

[Code]
function IsPortableUpdate: Boolean;
begin
  Result := ExpandConstant('{param:IVUPDATE|}') = 'portable';
end;

function IsUpdate: Boolean;
begin
  Result := IsPortableUpdate or (ExpandConstant('{param:IVUPDATE|}') = 'installed');
end;

function ShouldRestartViewer: Boolean;
begin
  Result := IsUpdate and (ExpandConstant('{param:IVNORELAUNCH|}') <> '1');
end;

function OpenProcess(Access: LongWord; Inherit: Boolean; ProcessId: LongWord): THandle;
  external 'OpenProcess@kernel32.dll stdcall';
function WaitForSingleObject(Handle: THandle; Milliseconds: LongWord): LongWord;
  external 'WaitForSingleObject@kernel32.dll stdcall';
function CloseHandle(Handle: THandle): Boolean;
  external 'CloseHandle@kernel32.dll stdcall';

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Viewer: THandle;
  Pid: Integer;
begin
  Result := '';
  if not IsUpdate then Exit;
  if not FileExists(ExpandConstant('{app}\ImageViewer.exe')) then
  begin
    Result := 'Image Viewer could not be found in the update folder.';
    Exit;
  end;
  { Wait for the initiating instance to release its executable and codecs.
    Never terminate another viewer or restart Windows. }
  Pid := StrToIntDef(ExpandConstant('{param:IVPID|0}'), 0);
  if Pid <= 0 then Exit;
  Viewer := OpenProcess($00100000, False, Pid);
  if Viewer <> 0 then
  begin
    if WaitForSingleObject(Viewer, 15000) <> 0 then
      Result := 'Close Image Viewer and try the update again.';
    CloseHandle(Viewer);
  end;
end;
