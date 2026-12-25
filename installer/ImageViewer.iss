; Build with .\build.ps1 -Setup. Include only the production codec bundle.
#define Binary AddBackslash(SourcePath) + "..\dist\ImageViewer.exe"
#define ViewerVersion GetFileProductVersion(Binary)
#define PictureID "ImageViewer.Native.Picture"
#define AppKey "ImageViewer.Native"
#define ViewerVerb "ImageViewer.Native.Open"
#include "..\.build\viewer-formats.iss"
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
SelectTasksLabel2=To open any supported image, right-click it and choose Show more options, then Open in Image Viewer.
FinishedHeadingLabel=Image Viewer is ready
FinishedLabel=Image Viewer {#ViewerVersion} has been installed for your Windows account.
FinishedLabelNoIcons=Image Viewer {#ViewerVersion} has been installed for your Windows account.

[Tasks]
Name: "startmenu"; Description: "Add Image Viewer to the &Start menu"; Check: not IsPortableUpdate
Name: "desktopicon"; Description: "Create a &desktop shortcut"; Flags: unchecked; Check: not IsPortableUpdate
Name: "openwith"; Description: "Add &Open in Image Viewer for all {#DimOf(Extensions)} supported file types"; Check: not IsPortableUpdate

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
; Register the viewer as a choice. Windows owns extension defaults and UserChoice.
Root: HKCU; Subkey: "{#Software}\Classes\{#PictureID}"; ValueType: string; ValueData: "Picture"; Flags: uninsdeletekey; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\{#PictureID}\DefaultIcon"; ValueType: string; ValueData: """{app}\ImageViewer.exe"",0"; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\{#PictureID}\Application"; ValueType: string; ValueName: "ApplicationName"; ValueData: "Image Viewer"; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\{#PictureID}\Application"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: """{app}\ImageViewer.exe"",0"; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\{#PictureID}\shell\open\command"; ValueType: string; ValueData: """{app}\ImageViewer.exe"" ""%1"""; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\{#AppKey}"; Flags: uninsdeletekeyifempty; Tasks: openwith
; Use the friendly name on the ProgID. An explicit Capabilities\ApplicationName
; would need to match the internal RegisteredApplications key exactly.
Root: HKCU; Subkey: "{#Software}\{#AppKey}\Capabilities"; ValueName: "ApplicationName"; Flags: deletevalue; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\{#AppKey}\Capabilities"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "Open, browse, rotate and copy pictures."; Flags: uninsdeletekey; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\{#AppKey}\Capabilities"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: """{app}\ImageViewer.exe"",0"; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\RegisteredApplications"; ValueType: string; ValueName: "{#AppKey}"; ValueData: "{#Software}\{#AppKey}\Capabilities"; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: openwith

Root: HKCU; Subkey: "{#Software}\Classes\SystemFileAssociations"; Flags: uninsdeletekeyifempty; Tasks: openwith
#define Index
#sub RegisterExtension
Root: HKCU; Subkey: "{#Software}\Classes\{#Extensions[Index]}"; Flags: uninsdeletekeyifempty; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\{#Extensions[Index]}\OpenWithProgids"; ValueType: string; ValueName: "{#PictureID}"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\{#AppKey}\Capabilities\FileAssociations"; ValueType: string; ValueName: "{#Extensions[Index]}"; ValueData: "{#PictureID}"; Tasks: openwith
; A secondary verb works even when a different app owns double-click.
Root: HKCU; Subkey: "{#Software}\Classes\SystemFileAssociations\{#Extensions[Index]}"; Flags: uninsdeletekeyifempty; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\SystemFileAssociations\{#Extensions[Index]}\shell"; Flags: uninsdeletekeyifempty; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\SystemFileAssociations\{#Extensions[Index]}\shell\{#ViewerVerb}"; ValueType: string; ValueData: "Open in Image Viewer"; Flags: uninsdeletekey; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\SystemFileAssociations\{#Extensions[Index]}\shell\{#ViewerVerb}"; ValueType: string; ValueName: "Icon"; ValueData: """{app}\ImageViewer.exe"",0"; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\SystemFileAssociations\{#Extensions[Index]}\shell\{#ViewerVerb}"; ValueType: string; ValueName: "MultiSelectModel"; ValueData: "Single"; Tasks: openwith
Root: HKCU; Subkey: "{#Software}\Classes\SystemFileAssociations\{#Extensions[Index]}\shell\{#ViewerVerb}\command"; ValueType: string; ValueData: """{app}\ImageViewer.exe"" ""%1"""; Tasks: openwith
#endsub
#for {Index = 0; Index < DimOf(Extensions); Index++} RegisterExtension

[Run]
Filename: "{app}\ImageViewer.exe"; WorkingDir: "{app}"; Description: "&Launch Image Viewer"; Flags: nowait postinstall skipifsilent; Check: not IsUpdate
Filename: "ms-settings:defaultapps?registeredAppUser={#AppKey}"; WorkingDir: "{app}"; Description: "Choose &double-click defaults in Windows Settings"; Flags: shellexec nowait postinstall unchecked skipifsilent; Tasks: openwith; Check: not IsUpdate
#ifdef TestShell
Filename: "{app}\ImageViewer.exe"; WorkingDir: "{app}"; Flags: nowait runhidden; Check: ShouldRestartViewer
#else
Filename: "{app}\ImageViewer.exe"; WorkingDir: "{app}"; Flags: nowait; Check: ShouldRestartViewer
#endif

[Code]
const
  ViewerKey = '{#Software}\{#AppKey}';
  ExeKey = '{#Software}\Classes\Applications\ImageViewer.exe';
  CommandKey = '{#Software}\Classes\Applications\ImageViewer.exe\shell\open\command';
  TypesKey = '{#Software}\Classes\Applications\ImageViewer.exe\SupportedTypes';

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

{ Windows may remember a file picker choice as Applications\ImageViewer.exe.
  Fix an obsolete development path without changing any UserChoice values.
  Never take the name from another working or machine-wide registration. }
function CanUseExeName(const Target, Current: String; Owned: Boolean): Boolean;
var
  Previous: String;
begin
  Result := False;
  if (Current = '') then begin
    Result := Owned or (not RegKeyExists(HKCU, ExeKey) and not RegKeyExists(HKLM, ExeKey));
    Exit;
  end;
  if Owned and (CompareText(Current, Target) = 0) then begin
    Result := True;
    Exit;
  end;
  if (Length(Current) <= 7) or (Current[1] <> '"') or
     (Copy(Current, Length(Current)-5, 6) <> '" "%1"') then Exit;
  Previous := Copy(Current, 2, Length(Current)-7);
  if (Length(Previous) < 3) or (Copy(Previous, 2, 2) <> ':\') or
     (CompareText(ExtractFileName(Previous), 'ImageViewer.exe') <> 0) or
     (CompareText(ExtractFileName(ExtractFileDir(Previous)), '.build') <> 0) then Exit;
  Result := not FileExists(Previous);
end;

procedure RegisterExe;
var
  Current, Target, Saved: String;
  Owned: Boolean;
  Types: TArrayOfString;
  I: Integer;
begin
  Target := ExpandConstant('"{app}\ImageViewer.exe" "%1"');
  RegQueryStringValue(HKCU, CommandKey, '', Current);
  Owned := RegQueryStringValue(HKCU, ViewerKey, 'RegisteredCommand', Saved) and
           (CompareText(Saved, Target) = 0);
  if not CanUseExeName(Target, Current, Owned) then Exit;
  if not RegWriteStringValue(HKCU, CommandKey, '', Target) then Exit;
  RegWriteStringValue(HKCU, ViewerKey, 'RegisteredCommand', Target);

  { Leave any pre-existing list of types intact. }
  if RegKeyExists(HKCU, TypesKey) and
     not RegValueExists(HKCU, ViewerKey, 'ManagedTypes') then Exit;
  if RegGetValueNames(HKCU, ViewerKey + '\Capabilities\FileAssociations', Types) then begin
    RegWriteStringValue(HKCU, ViewerKey, 'ManagedTypes', Target);
    for I := 0 to GetArrayLength(Types)-1 do
      if not RegValueExists(HKCU, TypesKey, Types[I]) then
        RegWriteStringValue(HKCU, TypesKey, Types[I], '');
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and not IsPortableUpdate and WizardIsTaskSelected('openwith') then
    RegisterExe;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Current, Saved, Target, Value: String;
  Types: TArrayOfString;
  I: Integer;
begin
  if CurUninstallStep <> usUninstall then Exit;
  Target := ExpandConstant('"{app}\ImageViewer.exe" "%1"');
  if not RegQueryStringValue(HKCU, ViewerKey, 'RegisteredCommand', Saved) or
     (CompareText(Saved, Target) <> 0) then Exit;
  if RegQueryStringValue(HKCU, CommandKey, '', Current) and (CompareText(Current, Target) = 0) then begin
    if RegQueryStringValue(HKCU, ViewerKey, 'ManagedTypes', Saved) and
       (CompareText(Saved, Target) = 0) and
       RegGetValueNames(HKCU, ViewerKey + '\Capabilities\FileAssociations', Types) then begin
      for I := 0 to GetArrayLength(Types)-1 do
        if RegQueryStringValue(HKCU, TypesKey, Types[I], Value) and (Value = '') then
          RegDeleteValue(HKCU, TypesKey, Types[I]);
      RegDeleteKeyIfEmpty(HKCU, TypesKey);
    end;
    RegDeleteValue(HKCU, CommandKey, '');
    RegDeleteKeyIfEmpty(HKCU, CommandKey);
    RegDeleteKeyIfEmpty(HKCU, ExeKey + '\shell\open');
    RegDeleteKeyIfEmpty(HKCU, ExeKey + '\shell');
    RegDeleteKeyIfEmpty(HKCU, ExeKey);
    RegDeleteKeyIfEmpty(HKCU, '{#Software}\Classes\Applications');
  end;
  RegDeleteValue(HKCU, ViewerKey, 'RegisteredCommand');
  RegDeleteValue(HKCU, ViewerKey, 'ManagedTypes');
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
