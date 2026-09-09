; MusicTag installer (Inno Setup 6) — DORMANT.
;
; This is the skeleton for a *future, separate* Windows front-end. The current MusicTag is a
; native KDE/Qt6 app (Linux only) built from packaging/fedora/. There is no Windows GUI to
; package right now: the Avalonia app this script used to install has been removed. It is kept
; here so a Windows front-end effort can reuse the cross-platform pieces — MusicTag.Core
; (core/) and the musictag-core JSON-RPC helper (core-host/, publishable for win-x64) — over
; the same protocol documented in core-host/PROTOCOL.md.
;
; When revived, that front-end supplies its own executable, its own Explorer context-menu
; registration, and its own [Files]/publish step; the [Setup] identity below (AppId) must be
; kept so updates chain correctly.

#define MyAppName "MusicTag"
#define MyAppVersion "1.15"
#define MyAppPublisher "FarPrince"
#define MyAppURL "https://github.com/FarPrince/MP3Tag"
#define MyAppExeName "MusicTag.exe"
#define PublishDir "..\src\MusicTag.App\bin\Release\net8.0\win-x64\publish"

[Setup]
; Fixed, permanent identity for this app across versions/updates — do not regenerate.
AppId={{FAECFC12-FA2F-4843-BAE7-F2DBB2EF6BCA}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
; Per-user, no-admin install by default (matches the app's own HKCU-only Explorer-integration
; design — nothing this installer or the app does ever needs elevation), while still letting a
; user who wants an all-users install choose that via the elevation dialog.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputDir=output
OutputBaseFilename=MusicTag-Setup-{#MyAppVersion}
SetupIconFile=..\src\MusicTag.App\Assets\logo.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked

[Files]
Source: "{#PublishDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Parameters: "--register-file-manager"; Flags: runhidden waituntilterminated; StatusMsg: "Registering Explorer context menu entries..."
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
; Runs before Inno removes the app's files, while MusicTag.exe still exists on disk —
; cleans up the HKCU context-menu entries the [Run] step above added.
Filename: "{app}\{#MyAppExeName}"; Parameters: "--unregister-file-manager"; Flags: runhidden waituntilterminated; RunOnceId: "UnregisterExplorer"
