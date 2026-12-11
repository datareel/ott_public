; Copyright (c) 2022-2026 DataReel Software Development
; SPDX-License-Identifier: GPL-3.0-or-later
; ott.iss: the OTT installer (Inno Setup 6), made by package_windows.ps1 from the staged install tree:
;   ISCC /DAppVer=2026.001-beta1 /DStage=DIR /DRepo=DIR /OOUT ott.iss
; The programs link the static MSVC runtime (/MT): nothing but Windows itself is needed, so no Visual C++ runtime.
; Installs for the user (no admin): {localappdata}\Programs\OTT\bin and share; Start menu shortcuts for the launcher,
; the monitor and a command prompt with ott on the PATH. Not financial advice: for data analysis only.
#ifndef AppVer
  #define AppVer "0"
#endif
[Setup]
AppId={{6F1C2B4E-0A7D-4C1E-9B33-0773A7E5C011}
AppName=OTT (Open Trading Tools)
AppVersion={#AppVer}
AppPublisher=DataReel Software Development
AppPublisherURL=https://ocacore.com
DefaultDirName={localappdata}\Programs\OTT
DefaultGroupName=OTT
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=ott-{#AppVer}-windows_x64-setup
SetupIconFile={#Repo}\share\icons\ott.ico
UninstallDisplayIcon={app}\bin\ott_launcher.exe
LicenseFile={#Repo}\LICENSE
InfoBeforeFile={#Repo}\NOTICE
Compression=lzma2
SolidCompression=yes
ChangesEnvironment=yes

[Files]
Source: "{#Stage}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{group}\OTT Apps"; Filename: "{app}\bin\ott_launcher.exe"
Name: "{group}\OTT Monitor"; Filename: "{app}\bin\ott_monitor.exe"
Name: "{group}\OTT Documentation"; Filename: "{app}\share\ott\docs\html\index.html"; Comment: "The OTT manual, command reference and examples"
Name: "{group}\OTT command prompt"; Filename: "{cmd}"; Parameters: "/k set PATH={app}\bin;%PATH% && ott version"
Name: "{group}\Uninstall OTT"; Filename: "{uninstallexe}"

[Registry]
Root: HKCU; Subkey: "Environment"; ValueType: expandsz; ValueName: "Path"; ValueData: "{olddata};{app}\bin"; Check: NeedsPath('{app}\bin')

[Run]
Filename: "{app}\bin\ott_launcher.exe"; Description: "Start the OTT launcher"; Flags: nowait postinstall skipifsilent

[Code]
function NeedsPath(Dir: string): Boolean;
var Old: string;
begin
  if not RegQueryStringValue(HKCU, 'Environment', 'Path', Old) then begin Result := True; exit; end;
  Result := Pos(';' + Uppercase(ExpandConstant(Dir)) + ';', ';' + Uppercase(Old) + ';') = 0;
end;
